#pragma once

#include <cstddef>
#include <cstdint>

struct GnssFix {
    int32_t latitudeMicrodegrees;
    int32_t longitudeMicrodegrees;
    uint32_t utcMillisecondsOfDay;
    uint32_t acquiredAtMs;
    uint16_t hdopHundredths;
    uint8_t satellites;
    uint8_t quality;
};

class GnssReceiver {
public:
    void consume(char byte, uint32_t nowMs);
    void expire(uint32_t nowMs);
    bool fixAt(uint32_t nowMs, GnssFix& fix) const;

private:
    void finishSentence(uint32_t nowMs);

    static constexpr uint32_t maxFixAgeMs = 2500;
    char sentence[128]{};
    size_t length = 0;
    GnssFix latest{};
};
