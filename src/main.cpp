#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <RadioLib.h>
#include <SPI.h>

#include "gnss.h"

namespace {

// T096 front-end and peripheral power pins from the pinned MeshCore target.
constexpr uint8_t femPowerPin = 30;  // P0.30
constexpr uint8_t femShutdownPin = 12;  // P0.12, CSD
constexpr uint8_t femTxControlPin = 41;  // P1.09, CTX
constexpr uint8_t peripheralPowerPin = 26;  // P0.26
constexpr uint8_t spreadingFactor = MESH_FINDER_RX_SF;
constexpr uint16_t preambleSymbols = spreadingFactor <= 8 ? 32 : 16;
constexpr uint32_t statusIntervalMs = 5000;
constexpr uint32_t gnssBaud = 115200;
constexpr size_t gnssBytesPerLoop = 128;

struct Observation {
    uint32_t receivedAtMs;
    float rssiDbm;
    float snrDb;
    uint8_t frameBytes;
    bool hasFix;
    GnssFix fix;
};

Module radioModule(LORA_CS, SX126X_DIO1, SX126X_RESET, SX126X_BUSY, SPI);
SX1262 radio(&radioModule);
GnssReceiver gnss;
Observation latestObservation;

int16_t radioStatus;
uint32_t receivedPackets;
uint32_t rejectedPackets;
uint32_t geotaggedPackets;
uint32_t lastStatusAt;

void setOutput(uint8_t pin, uint8_t level) {
    digitalWrite(pin, level);
    pinMode(pin, OUTPUT);
}

int16_t configureRadio() {
    SPI.setPins(PIN_SPI_MISO, PIN_SPI_SCK, PIN_SPI_MOSI);
    SPI.begin();

    // RadioLib's initializer requires a power value even for RX-only use.
    constexpr int8_t minimumOutputPowerDbm = -9;
    int16_t status = radio.begin(MESH_FINDER_RX_FREQ_MHZ, MESH_FINDER_RX_BW_KHZ,
                                 spreadingFactor, MESH_FINDER_RX_CR,
                                 RADIOLIB_SX126X_SYNC_WORD_PRIVATE, minimumOutputPowerDbm,
                                 preambleSymbols, SX126X_DIO3_TCXO_VOLTAGE);
    if (status != RADIOLIB_ERR_NONE) {
        return status;
    }
    status = radio.setDio2AsRfSwitch(true);
    if (status != RADIOLIB_ERR_NONE) {
        return status;
    }
    status = radio.setCRC(1);
    if (status != RADIOLIB_ERR_NONE) {
        return status;
    }
    return radio.setRxBoostedGainMode(true);
}

void armReceiver() {
    // Single RX keeps the completed frame available until the loop reads it.
    constexpr RadioLibIrqFlags_t receiveEvents = RADIOLIB_IRQ_RX_DEFAULT_MASK
        | (1UL << RADIOLIB_IRQ_HEADER_ERR) | (1UL << RADIOLIB_IRQ_CRC_ERR);
    radioStatus = radio.startReceive(RADIOLIB_SX126X_RX_TIMEOUT_NONE,
                                     RADIOLIB_IRQ_RX_DEFAULT_FLAGS, receiveEvents);
    if (radioStatus != RADIOLIB_ERR_NONE) {
        digitalWrite(femShutdownPin, LOW);
        digitalWrite(femPowerPin, LOW);
    }
}

bool acquirePacket(uint32_t receivedAtMs) {
    const uint32_t flags = radio.getIrqFlags();
    if (!(flags & RADIOLIB_SX126X_IRQ_RX_DONE)) {
        return false;
    }

    uint8_t packet[RADIOLIB_SX126X_MAX_PACKET_LENGTH];
    const size_t length = radio.getPacketLength();
    if (length == 0 || length > sizeof(packet)) {
        return false;
    }
    if (radio.readData(packet, length) != RADIOLIB_ERR_NONE) {
        return false;
    }
    bool hasCrc = false;
    if (radio.getLoRaRxHeaderInfo(nullptr, &hasCrc) != RADIOLIB_ERR_NONE || !hasCrc) {
        return false;
    }

    // Both metrics describe this completed single-RX frame until re-arming.
    Observation observation{};
    observation.receivedAtMs = receivedAtMs;
    observation.rssiDbm = radio.getRSSI();
    observation.snrDb = radio.getSNR();
    observation.frameBytes = length;
    observation.hasFix = gnss.fixAt(receivedAtMs, observation.fix);
    latestObservation = observation;
    if (observation.hasFix) {
        ++geotaggedPackets;
    }
    return true;
}

void pollGnss() {
    for (size_t read = 0; read < gnssBytesPerLoop && Serial1.available() > 0; ++read) {
        const int byte = Serial1.read();
        if (byte < 0) {
            break;
        }
        gnss.consume(static_cast<char>(byte), millis());
    }
    gnss.expire(millis());
}

void reportStatus(uint32_t nowMs) {
    // Both lines fit in the pinned core's 256-byte CDC transmit buffer.
    constexpr int statusBufferSpace = 256;
    if (Serial && Serial.availableForWrite() >= statusBufferSpace) {
        GnssFix currentFix{};
        Serial.print("Mesh-Finder RX status=");
        Serial.print(radioStatus);
        Serial.print(" ok=");
        Serial.print(receivedPackets);
        Serial.print(" dropped=");
        Serial.print(rejectedPackets);
        Serial.print(" tagged=");
        Serial.print(geotaggedPackets);
        Serial.print(" gnss=");
        Serial.println(gnss.fixAt(nowMs, currentFix) ? "fix" : "no-fix");
        if (receivedPackets == 0) {
            return;
        }
        const Observation& observation = latestObservation;
        Serial.print("RX ms=");
        Serial.print(observation.receivedAtMs);
        Serial.print(" bytes=");
        Serial.print(observation.frameBytes);
        Serial.print(" rssi_dbm=");
        Serial.print(observation.rssiDbm, 1);
        Serial.print(" snr_db=");
        Serial.print(observation.snrDb, 2);
        if (observation.hasFix) {
            Serial.print(" fix_age_ms=");
            Serial.print(observation.receivedAtMs - observation.fix.acquiredAtMs);
            Serial.print(" quality=");
            Serial.print(observation.fix.quality);
            Serial.print(" sats=");
            Serial.print(observation.fix.satellites);
            Serial.print(" hdop_x100=");
            Serial.print(observation.fix.hdopHundredths);
            Serial.print(" utc_ms=");
            Serial.print(observation.fix.utcMillisecondsOfDay);
            Serial.print(" lat_e6=");
            Serial.print(observation.fix.latitudeMicrodegrees);
            Serial.print(" lon_e6=");
            Serial.print(observation.fix.longitudeMicrodegrees);
        }
        Serial.println();
    }
}

}  // namespace

void setup() {
    setOutput(femPowerPin, LOW);
    setOutput(femShutdownPin, LOW);
    setOutput(femTxControlPin, LOW);
    setOutput(LED_BUILTIN, LOW);
    setOutput(GPS_EN, HIGH);
    setOutput(peripheralPowerPin, LOW);
    setOutput(GPS_RESET, HIGH);
    // This Arduino core takes MCU RX first. UC6580 TX is wired to P0.23.
    Serial1.setPins(PIN_SERIAL1_RX, PIN_SERIAL1_TX);
    Serial1.begin(gnssBaud);
    digitalWrite(peripheralPowerPin, HIGH);
    digitalWrite(GPS_EN, LOW);
    Serial.begin(115200);

    radioStatus = configureRadio();
    if (radioStatus == RADIOLIB_ERR_NONE) {
        // With CTX low, enabling the front end selects its receive/LNA path.
        digitalWrite(femPowerPin, HIGH);
        delay(1);
        digitalWrite(femShutdownPin, HIGH);
        armReceiver();
    }
}

void loop() {
    if (radioStatus == RADIOLIB_ERR_NONE && digitalRead(SX126X_DIO1) == HIGH) {
        if (acquirePacket(millis())) {
            ++receivedPackets;
        } else {
            ++rejectedPackets;
        }
        armReceiver();
    }

    pollGnss();
    const uint32_t now = millis();
    if (now - lastStatusAt >= statusIntervalMs) {
        lastStatusAt = now;
        reportStatus(now);
    }
    delay(1);
}
