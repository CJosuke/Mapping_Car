#include "speaker_sounds.h"

#include <cctype>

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

        bool equalsIgnoreCase(const char *lhs, const char *rhs)
        {
            while (*lhs != '\0' && *rhs != '\0')
            {
                const unsigned char leftChar = static_cast<unsigned char>(*lhs);
                const unsigned char rightChar = static_cast<unsigned char>(*rhs);
                if (std::tolower(leftChar) != std::tolower(rightChar))
                {
                    return false;
                }
                ++lhs;
                ++rhs;
            }
            return *lhs == '\0' && *rhs == '\0';
        }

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
            {660, 120, 30},
            {880, 110, 30},
            {990, 130, 20},
            {1320, 160, 35},
            {990, 120, 25},
            {1320, 170, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playMad()
    {
        static const Note notes[] = {
            {220, 170, 20},
            {196, 170, 20},
            {185, 180, 25},
            {175, 200, 25},
            {165, 220, 25},
            {140, 260, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playThinking()
    {
        static const Note notes[] = {
            {600, 100, 60},
            {0, 90, 30},
            {720, 110, 65},
            {0, 90, 30},
            {840, 120, 25},
            {780, 130, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playCurious()
    {
        static const Note notes[] = {
            {520, 90, 25},
            {620, 90, 25},
            {760, 100, 35},
            {680, 100, 20},
            {880, 150, 20},
            {760, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playHappy1()
    {
        playHappy();
    }

    void playHappy2()
    {
        static const Note notes[] = {
            {740, 110, 25},
            {932, 120, 25},
            {1175, 140, 30},
            {1397, 130, 25},
            {1175, 140, 20},
            {1568, 190, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playAngry1()
    {
        playMad();
    }

    void playAngry2()
    {
        static const Note notes[] = {
            {180, 200, 25},
            {160, 210, 20},
            {140, 220, 25},
            {210, 180, 25},
            {160, 240, 25},
            {120, 280, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playSleepy()
    {
        static const Note notes[] = {
            {440, 150, 40},
            {0, 120, 35},
            {392, 170, 40},
            {0, 120, 35},
            {349, 200, 40},
            {330, 240, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playHigh()
    {
        static const Note notes[] = {
            {1046, 80, 25},
            {1175, 80, 25},
            {1319, 90, 25},
            {1568, 100, 25},
            {1760, 120, 30},
            {1975, 140, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playSad()
    {
        static const Note notes[] = {
            {294, 180, 30},
            {262, 190, 30},
            {247, 200, 35},
            {220, 220, 35},
            {196, 240, 35},
            {175, 260, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playAnnoyed()
    {
        static const Note notes[] = {
            {740, 100, 25},
            {660, 100, 25},
            {740, 100, 25},
            {660, 100, 25},
            {620, 130, 25},
            {560, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playCurious1()
    {
        playCurious();
    }

    void playCurious2()
    {
        static const Note notes[] = {
            {440, 80, 25},
            {494, 90, 25},
            {587, 100, 25},
            {659, 100, 30},
            {587, 110, 25},
            {740, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playExcited()
    {
        static const Note notes[] = {
            {660, 90, 25},
            {880, 100, 20},
            {1046, 90, 20},
            {1320, 100, 25},
            {1760, 140, 25},
            {1320, 180, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playFocused()
    {
        static const Note notes[] = {
            {523, 120, 25},
            {659, 120, 25},
            {783, 120, 25},
            {659, 120, 25},
            {783, 150, 25},
            {659, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playPlayful()
    {
        static const Note notes[] = {
            {587, 100, 25},
            {740, 110, 25},
            {880, 120, 25},
            {740, 100, 25},
            {659, 110, 25},
            {587, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playProud()
    {
        static const Note notes[] = {
            {392, 150, 30},
            {523, 150, 30},
            {659, 170, 30},
            {783, 200, 30},
            {659, 190, 30},
            {523, 220, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playRelaxed()
    {
        static const Note notes[] = {
            {330, 180, 40},
            {392, 200, 40},
            {440, 200, 40},
            {523, 220, 40},
            {440, 220, 40},
            {392, 240, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playConfused()
    {
        static const Note notes[] = {
            {440, 100, 30},
            {392, 100, 30},
            {494, 100, 30},
            {440, 120, 30},
            {349, 140, 30},
            {392, 180, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playNervous()
    {
        static const Note notes[] = {
            {262, 90, 25},
            {294, 90, 25},
            {330, 90, 25},
            {262, 90, 25},
            {294, 100, 25},
            {349, 140, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playWarning()
    {
        static const Note notes[] = {
            {220, 140, 25},
            {175, 140, 25},
            {220, 140, 25},
            {175, 140, 25},
            {220, 180, 25},
            {185, 220, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playVictory()
    {
        static const Note notes[] = {
            {392, 140, 20},
            {523, 150, 20},
            {659, 170, 20},
            {783, 180, 20},
            {659, 200, 20},
            {783, 220, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playIdle()
    {
        static const Note notes[] = {
            {294, 130, 35},
            {0, 80, 20},
            {294, 130, 35},
            {0, 80, 20},
            {392, 150, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playSurprised()
    {
        static const Note notes[] = {
            {440, 80, 25},
            {587, 100, 25},
            {740, 120, 25},
            {880, 130, 25},
            {1175, 160, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playCalm()
    {
        static const Note notes[] = {
            {262, 180, 35},
            {330, 180, 35},
            {392, 200, 35},
            {440, 220, 35},
            {392, 220, 35},
            {330, 260, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playDetermined()
    {
        static const Note notes[] = {
            {330, 110, 25},
            {392, 120, 25},
            {440, 120, 25},
            {523, 140, 25},
            {587, 150, 20},
            {659, 180, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playCheerful()
    {
        static const Note notes[] = {
            {440, 120, 20},
            {587, 120, 20},
            {659, 140, 20},
            {587, 120, 20},
            {740, 180, 20},
            {659, 200, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playConfident()
    {
        static const Note notes[] = {
            {392, 120, 25},
            {523, 140, 25},
            {659, 150, 25},
            {783, 170, 25},
            {659, 170, 25},
            {523, 220, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    void playDreamy()
    {
        static const Note notes[] = {
            {330, 160, 40},
            {392, 180, 40},
            {494, 200, 40},
            {587, 220, 40},
            {494, 200, 40},
            {392, 260, 0}};
        playPattern(notes, sizeof(notes) / sizeof(notes[0]));
    }

    bool playSoundByName(const char *name)
    {
        if (name == nullptr)
        {
            return false;
        }

        const char *trimmed = name;
        while (*trimmed == ' ' || *trimmed == '\t' || *trimmed == '!' || *trimmed == ':' || *trimmed == '-')
        {
            ++trimmed;
        }

        if (*trimmed == '\0')
        {
            return false;
        }

        if (equalsIgnoreCase(trimmed, "happy") || equalsIgnoreCase(trimmed, "happy1") || equalsIgnoreCase(trimmed, "j"))
        {
            playHappy1();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "happy2") || equalsIgnoreCase(trimmed, "joyful"))
        {
            playHappy2();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "angry") || equalsIgnoreCase(trimmed, "angry1") || equalsIgnoreCase(trimmed, "mad") || equalsIgnoreCase(trimmed, "m"))
        {
            playAngry1();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "angry2"))
        {
            playAngry2();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "sleepy") || equalsIgnoreCase(trimmed, "b"))
        {
            playSleepy();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "high") || equalsIgnoreCase(trimmed, "y"))
        {
            playHigh();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "sad") || equalsIgnoreCase(trimmed, "q"))
        {
            playSad();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "annoyed"))
        {
            playAnnoyed();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "curious") || equalsIgnoreCase(trimmed, "curious1") || equalsIgnoreCase(trimmed, "c"))
        {
            playCurious1();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "curious2"))
        {
            playCurious2();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "excited"))
        {
            playExcited();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "focused"))
        {
            playFocused();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "playful"))
        {
            playPlayful();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "proud"))
        {
            playProud();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "relaxed"))
        {
            playRelaxed();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "confused"))
        {
            playConfused();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "nervous"))
        {
            playNervous();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "warning"))
        {
            playWarning();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "victory"))
        {
            playVictory();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "idle"))
        {
            playIdle();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "surprised"))
        {
            playSurprised();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "calm"))
        {
            playCalm();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "determined"))
        {
            playDetermined();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "cheerful"))
        {
            playCheerful();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "confident"))
        {
            playConfident();
            return true;
        }
        if (equalsIgnoreCase(trimmed, "dreamy"))
        {
            playDreamy();
            return true;
        }

        return false;
    }

    void printSoundCatalog(Stream &out)
    {
        out.println("  Available sound names: happy1, happy2, angry1, angry2, sleepy, high, sad, annoyed, curious1, curious2, excited, focused, playful, proud, relaxed, confused, nervous, warning, victory, idle, surprised, calm, determined, cheerful, confident, dreamy");
    }
} // namespace speaker_sounds
