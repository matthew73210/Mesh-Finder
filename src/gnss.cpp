#include "gnss.h"

#include <cstring>

namespace {

bool isDigit(char byte) {
    return byte >= '0' && byte <= '9';
}

int hexDigit(char byte) {
    if (isDigit(byte)) {
        return byte - '0';
    }
    if (byte >= 'A' && byte <= 'F') {
        return byte - 'A' + 10;
    }
    return -1;
}

char* checkedPayloadEnd(char* sentence, size_t length) {
    if (length < 4 || sentence[length - 3] != '*') {
        return nullptr;
    }
    char* end = sentence + length - 3;
    uint8_t checksum = 0;
    for (const char* byte = sentence + 1; byte != end; ++byte) {
        checksum ^= static_cast<uint8_t>(*byte);
    }
    const int high = hexDigit(end[1]);
    const int low = hexDigit(end[2]);
    return high >= 0 && low >= 0 && checksum == high * 16 + low ? end : nullptr;
}

bool decimal(const char* field, size_t minIntegerDigits, size_t maxIntegerDigits,
             uint32_t& integer, uint32_t& fraction, uint8_t fractionPlaces) {
    integer = 0;
    fraction = 0;
    size_t digits = 0;
    while (isDigit(*field)) {
        if (++digits > maxIntegerDigits) {
            return false;
        }
        integer = integer * 10 + (*field++ - '0');
    }
    if (digits < minIntegerDigits) {
        return false;
    }
    uint8_t places = 0;
    if (*field == '.') {
        if (!isDigit(*++field)) {
            return false;
        }
        while (isDigit(*field)) {
            if (places < fractionPlaces) {
                fraction = fraction * 10 + (*field - '0');
                ++places;
            }
            ++field;
        }
    }
    for (; places < fractionPlaces; ++places) {
        fraction *= 10;
    }
    return *field == '\0';
}

bool coordinate(const char* field, const char* hemisphere, uint8_t degreeDigits,
                int32_t maxDegrees, char positive, char negative, int32_t& result) {
    uint32_t degreesMinutes, fraction;
    const size_t integerDigits = degreeDigits + 2;
    if (!decimal(field, integerDigits, integerDigits, degreesMinutes, fraction, 6)
        || *hemisphere == '\0' || hemisphere[1] != '\0') {
        return false;
    }
    const uint32_t degrees = degreesMinutes / 100;
    const uint32_t minutes = degreesMinutes % 100;
    if (minutes >= 60 || degrees > static_cast<uint32_t>(maxDegrees)
        || (degrees == static_cast<uint32_t>(maxDegrees) && (minutes != 0 || fraction != 0))
        || (*hemisphere != positive && *hemisphere != negative)) {
        return false;
    }
    const int32_t magnitude = degrees * 1000000 + (minutes * 1000000 + fraction) / 60;
    result = *hemisphere == negative ? -magnitude : magnitude;
    return true;
}

bool utcTime(const char* field, uint32_t& milliseconds) {
    uint32_t time, fraction;
    if (!decimal(field, 6, 6, time, fraction, 3)) {
        return false;
    }
    const uint32_t hours = time / 10000;
    const uint32_t minutes = time / 100 % 100;
    const uint32_t seconds = time % 100;
    if (hours >= 24 || minutes >= 60 || seconds >= 60) {
        return false;
    }
    milliseconds = (hours * 3600 + minutes * 60 + seconds) * 1000 + fraction;
    return true;
}

bool parseFix(char* fields, GnssFix& fix) {
    char* values[8];  // UTC, lat, N/S, lon, E/W, quality, satellites, HDOP.
    for (char*& value : values) {
        value = fields;
        char* comma = std::strchr(fields, ',');
        if (comma == nullptr) {
            return false;
        }
        *comma = '\0';
        fields = comma + 1;
    }

    // Unicore GGA reports single-point, differential, and fixed/float RTK fixes.
    const char quality = *values[5];
    if (quality == '\0' || values[5][1] != '\0' || std::strchr("1245", quality) == nullptr) {
        return false;
    }
    uint32_t satellites, hdop, fraction;
    if (!decimal(values[6], 1, 2, satellites, fraction, 0)
        || std::strchr(values[6], '.') != nullptr || satellites == 0
        || !decimal(values[7], 1, 2, hdop, fraction, 2)
        || !utcTime(values[0], fix.utcMillisecondsOfDay)
        || !coordinate(values[1], values[2], 2, 90, 'N', 'S', fix.latitudeMicrodegrees)
        || !coordinate(values[3], values[4], 3, 180, 'E', 'W', fix.longitudeMicrodegrees)) {
        return false;
    }
    fix.quality = quality - '0';
    fix.satellites = satellites;
    fix.hdopHundredths = hdop * 100 + fraction;
    return true;
}

}  // namespace

void GnssReceiver::consume(char byte, uint32_t nowMs) {
    if (byte == '$') {
        sentence[0] = byte;
        length = 1;
    } else if (length != 0) {
        if (byte == '\r' || byte == '\n') {
            finishSentence(nowMs);
            length = 0;
        } else if (byte < ' ' || byte > '~' || length == sizeof(sentence) - 1) {
            length = 0;
        } else {
            sentence[length++] = byte;
        }
    }
}

void GnssReceiver::finishSentence(uint32_t nowMs) {
    if (length < 11 || std::memcmp(sentence + 3, "GGA,", 4) != 0) {
        return;
    }
    char* end = checkedPayloadEnd(sentence, length);
    if (end == nullptr) {
        return;
    }
    *end = '\0';
    GnssFix fix{};
    if (parseFix(sentence + 7, fix)) {
        fix.acquiredAtMs = nowMs;
    }
    latest = fix;
}

bool GnssReceiver::fixAt(uint32_t nowMs, GnssFix& fix) const {
    if (latest.quality == 0 || nowMs - latest.acquiredAtMs > maxFixAgeMs) {
        return false;
    }
    fix = latest;
    return true;
}

void GnssReceiver::expire(uint32_t nowMs) {
    if (nowMs - latest.acquiredAtMs > maxFixAgeMs) {
        latest.quality = 0;
    }
}
