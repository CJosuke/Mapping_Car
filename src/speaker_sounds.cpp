#include "speaker_sounds.h"

namespace speaker_sounds
{
    namespace
    {
        struct Note
        {
            uint16_t frequency;
            uint16_t durationMs;
            uint16_t gapMs;
        };

        uint8_t pin = 255;
        uint8_t channel = 6;
        bool initialized = false;

        void playPattern(const Note *notes, size_t count)
        {
            if (!initialized)
            {
                return;
            }

            for (size_t i = 0; i < count; ++i)
            {
                if (notes[i].frequency == 0)
                {
                    ledcWriteTone(pin, 0);
                }
                else
                {
                    ledcWriteTone(pin, notes[i].frequency);
                }

                delay(notes[i].durationMs);
                ledcWriteTone(pin, 0);

                if (notes[i].gapMs > 0)
                {
                    delay(notes[i].gapMs);
                }
            }
        }
    } // namespace

    void begin(uint8_t speakerPin, uint8_t pwmChannel, uint8_t pwmResolutionBits)
    {
        pin = speakerPin;
        channel = pwmChannel;
        pinMode(pin, OUTPUT);
        ledcAttachChannel(pin, 2000, pwmResolutionBits, channel);
        ledcWriteTone(pin, 0);
        initialized = true;
    }

    void stop()
    {
        if (!initialized)
        {
            return;
        }

        ledcWriteTone(pin, 0);
    }

    void playHappy()
    {
        static const Note notes[] = {
            {880, 90, 25},
            {1175, 100, 25},
            {1568, 140, 40},
            {1319, 90, 20},
            {1760, 170, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playMad()
    {
        static const Note notes[] = {
            {220, 160, 20},
            {196, 160, 20},
            {185, 180, 25},
            {175, 200, 0},
            {165, 240, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playThinking()
    {
        static const Note notes[] = {
            {600, 90, 60},
            {0, 80, 30},
            {720, 90, 70},
            {0, 80, 30},
            {840, 120, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playCurious()
    {
        static const Note notes[] = {
            {520, 80, 25},
            {620, 80, 25},
            {760, 90, 35},
            {680, 80, 20},
            {920, 140, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }
} // namespace speaker_sounds
