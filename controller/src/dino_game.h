#pragma once

#include <Arduino.h>
#include <Adafruit_ST7789.h>
#include "ui_text.h"

// Dino-style endless runner for the AMOS RM controller. The stick controls it: up jumps, down ducks
// (and fast-falls in the air). It draws straight onto the 320 x 240 display and keeps its own
// records (high score per difficulty, total deaths, last selection) in flash.
class DinoGame
{
public:
    static constexpr uint8_t kCharacters = 3;
    static constexpr uint8_t kDifficulties = 3;

    static const char *characterName(uint8_t character, AppLanguage language = AppLanguage::English);
    static const char *difficultyName(uint8_t difficulty, AppLanguage language = AppLanguage::English);

    // Loads the saved records. Call once after the display is initialised.
    void begin(Adafruit_ST7789 &tft);

    // Clears the screen and starts a fresh run. Pass buttonHeld = true when the button that opened
    // the game is still down, so releasing it is not mistaken for a restart or exit.
    void start(uint8_t character, uint8_t difficulty, bool buttonHeld);

    // Call every loop pass while the game screen is active. stickUp is -1..1 (up positive).
    // Returns true when the player asked to leave (button held for about 0.8 s).
    bool update(float stickUp, bool buttonDown, uint32_t nowMs);

    // Draws a character standing still with its top-left corner at (x, y), 24 x 32 pixels.
    void drawCharacterPreview(int16_t x, int16_t y, uint8_t character);

    uint8_t savedCharacter() const { return savedCharacter_; }
    uint8_t savedDifficulty() const { return savedDifficulty_; }
    uint32_t bestScore() const;
    uint32_t highScore(uint8_t difficulty) const;
    uint32_t totalDeaths() const { return deaths_; }
    void setLanguage(AppLanguage language) { language_ = language; }

private:
    enum class State : uint8_t
    {
        Playing,
        GameOver
    };

    struct Obstacle
    {
        bool active = false;
        bool bird = false;
        float x = 0.0f;
        int16_t y = 0;
        int16_t w = 0;
        int16_t h = 0;
        int16_t cacti = 1;
        // Rectangle currently drawn on screen, so it can be erased next frame.
        bool drawn = false;
        int16_t drawnX = 0;
        int16_t drawnY = 0;
        int16_t drawnW = 0;
        int16_t drawnH = 0;
    };

    static constexpr uint8_t kMaxObstacles = 4;

    void resetRun();
    void step(float stickUp, float dt);
    void spawnObstacle();
    bool collides() const;
    void render();
    void drawHud();
    void drawObstacle(const Obstacle &obstacle, uint8_t frame);
    void drawCharacter(int16_t x, int16_t y, uint8_t character, bool ducking, uint8_t frame);
    void showGameOver();
    void saveRecords();
    void saveSelection();

    Adafruit_ST7789 *tft_ = nullptr;
    State state_ = State::Playing;

    uint8_t character_ = 0;
    uint8_t difficulty_ = 1;
    uint8_t savedCharacter_ = 0;
    uint8_t savedDifficulty_ = 1;
    uint32_t high_[kDifficulties] = {0, 0, 0};
    uint32_t deaths_ = 0;

    // Run state.
    float heightPx_ = 0.0f; // feet above the ground
    float velocity_ = 0.0f; // upward positive
    bool onGround_ = true;
    bool ducking_ = false;
    float speed_ = 0.0f;
    float score_ = 0.0f;
    float elapsed_ = 0.0f;
    float distanceSinceSpawn_ = 0.0f;
    float nextGapPx_ = 0.0f;
    Obstacle obstacles_[kMaxObstacles];

    // What is currently drawn.
    bool playerDrawn_ = false;
    int16_t drawnPlayerX_ = 0;
    int16_t drawnPlayerY_ = 0;
    int16_t drawnPlayerW_ = 0;
    int16_t drawnPlayerH_ = 0;
    int16_t drawnPlayerPose_ = -1;
    int32_t drawnScore_ = -1;
    uint32_t drawnHigh_ = 0;

    // Timing and button tracking.
    uint32_t lastFrameMs_ = 0;
    bool buttonHeld_ = false;
    bool ignoreUntilRelease_ = false;
    uint32_t downSinceMs_ = 0;
    AppLanguage language_ = AppLanguage::English;
};
