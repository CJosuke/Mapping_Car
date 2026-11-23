#include "dino_game.h"

#include <Preferences.h>

namespace
{
    constexpr int16_t kScreenWidth = 320;
    constexpr int16_t kGroundY = 200;
    constexpr int16_t kPlayerX = 40;
    constexpr int16_t kStandW = 24;
    constexpr int16_t kStandH = 32;
    constexpr int16_t kDuckW = 32;
    constexpr int16_t kDuckH = 16;

    // Jump apex = v^2 / 2g = about 75 px, airtime about 0.58 s.
    constexpr float kGravity = 1800.0f;
    constexpr float kJumpVelocity = 520.0f;
    constexpr float kFastFallExtra = 2600.0f;
    constexpr float kStickThreshold = 0.55f;
    constexpr float kScorePerPixel = 0.05f;
    constexpr uint32_t kExitHoldMs = 800U;
    constexpr uint32_t kMinFrameMs = 16U;

    constexpr uint16_t kCactusColor = 0x0540;
    constexpr uint16_t kBirdColor = ST77XX_YELLOW;
    constexpr uint16_t kWheelColor = 0x7BEF;

    struct Profile
    {
        float startSpeed;    // px/s
        float rampPerSecond; // px/s gained every second
        float maxSpeed;      // px/s
        uint32_t birdsFromScore;
        float gapSeconds; // base spacing between obstacles
        int maxCactiGroup;
    };

    // Easy / Normal / Hard. Every base gap is longer than the jump airtime so it stays beatable.
    const Profile kProfiles[DinoGame::kDifficulties] = {
        {150.0f, 4.5f, 320.0f, 300U, 1.70f, 1},
        {190.0f, 7.0f, 420.0f, 150U, 1.45f, 2},
        {240.0f, 10.0f, 520.0f, 60U, 1.25f, 3}};

    const char *const kCharacterNames[3][DinoGame::kCharacters] = {
        {"Dino", "Robot", "Cat"},
        {"Dino", "Robot", "Gato"},
        {"Dino", "Roboti", "Paka"}};
    const char *const kDifficultyNames[3][DinoGame::kDifficulties] = {
        {"Easy", "Normal", "Hard"},
        {"Facil", "Normal", "Dificil"},
        {"Rahisi", "Wastani", "Ngumu"}};

    uint8_t languageIndex(AppLanguage language)
    {
        const uint8_t idx = static_cast<uint8_t>(language);
        return (idx < 3) ? idx : 0;
    }

    Preferences prefs;

    bool overlaps(int16_t ax, int16_t ay, int16_t aw, int16_t ah, int16_t bx, int16_t by, int16_t bw, int16_t bh)
    {
        return ax < (bx + bw) && (ax + aw) > bx && ay < (by + bh) && (ay + ah) > by;
    }
} // namespace

const char *DinoGame::characterName(uint8_t character, AppLanguage language)
{
    return kCharacterNames[languageIndex(language)][character % kCharacters];
}

const char *DinoGame::difficultyName(uint8_t difficulty, AppLanguage language)
{
    return kDifficultyNames[languageIndex(language)][difficulty % kDifficulties];
}

uint32_t DinoGame::bestScore() const
{
    uint32_t best = 0;
    for (uint8_t i = 0; i < kDifficulties; ++i)
    {
        if (high_[i] > best)
        {
            best = high_[i];
        }
    }
    return best;
}

uint32_t DinoGame::highScore(uint8_t difficulty) const
{
    return high_[difficulty % kDifficulties];
}

void DinoGame::begin(Adafruit_ST7789 &tft)
{
    tft_ = &tft;

    // Opened read-write so the namespace is created on first use.
    prefs.begin("amosrm", false);
    high_[0] = prefs.getUInt("hi0", 0);
    high_[1] = prefs.getUInt("hi1", 0);
    high_[2] = prefs.getUInt("hi2", 0);
    deaths_ = prefs.getUInt("deaths", 0);
    savedCharacter_ = prefs.getUChar("char", 0) % kCharacters;
    savedDifficulty_ = prefs.getUChar("diff", 1) % kDifficulties;
    prefs.end();
}

void DinoGame::saveRecords()
{
    prefs.begin("amosrm", false);
    prefs.putUInt("hi0", high_[0]);
    prefs.putUInt("hi1", high_[1]);
    prefs.putUInt("hi2", high_[2]);
    prefs.putUInt("deaths", deaths_);
    prefs.end();
}

void DinoGame::saveSelection()
{
    if (savedCharacter_ == character_ && savedDifficulty_ == difficulty_)
    {
        return;
    }
    savedCharacter_ = character_;
    savedDifficulty_ = difficulty_;
    prefs.begin("amosrm", false);
    prefs.putUChar("char", character_);
    prefs.putUChar("diff", difficulty_);
    prefs.end();
}

void DinoGame::resetRun()
{
    state_ = State::Playing;
    heightPx_ = 0.0f;
    velocity_ = 0.0f;
    onGround_ = true;
    ducking_ = false;
    speed_ = kProfiles[difficulty_].startSpeed;
    score_ = 0.0f;
    elapsed_ = 0.0f;
    distanceSinceSpawn_ = 0.0f;
    nextGapPx_ = speed_ * 1.2f;
    for (Obstacle &obstacle : obstacles_)
    {
        obstacle = Obstacle{};
    }
    playerDrawn_ = false;
    drawnPlayerPose_ = -1;
    drawnScore_ = -1;

    tft_->fillScreen(ST77XX_BLACK);
    tft_->drawFastHLine(0, kGroundY, kScreenWidth, ST77XX_WHITE);
    render();
}

void DinoGame::start(uint8_t character, uint8_t difficulty, bool buttonHeld)
{
    character_ = character % kCharacters;
    difficulty_ = difficulty % kDifficulties;
    saveSelection();

    const uint32_t nowMs = millis();
    buttonHeld_ = buttonHeld;
    ignoreUntilRelease_ = buttonHeld;
    downSinceMs_ = nowMs;
    lastFrameMs_ = nowMs;
    resetRun();
}

bool DinoGame::update(float stickUp, bool buttonDown, uint32_t nowMs)
{
    // A short press-and-release on the game-over screen restarts; holding the button leaves.
    if (buttonDown && !buttonHeld_)
    {
        buttonHeld_ = true;
        downSinceMs_ = nowMs;
    }
    else if (!buttonDown && buttonHeld_)
    {
        buttonHeld_ = false;
        if (ignoreUntilRelease_)
        {
            ignoreUntilRelease_ = false;
        }
        else if (state_ == State::GameOver && (nowMs - downSinceMs_) < kExitHoldMs)
        {
            lastFrameMs_ = nowMs;
            resetRun();
            return false;
        }
    }

    if (buttonHeld_ && !ignoreUntilRelease_ && (nowMs - downSinceMs_) >= kExitHoldMs)
    {
        return true;
    }

    if ((nowMs - lastFrameMs_) < kMinFrameMs)
    {
        return false;
    }

    float dt = static_cast<float>(nowMs - lastFrameMs_) / 1000.0f;
    lastFrameMs_ = nowMs;
    if (dt > 0.05f)
    {
        dt = 0.05f;
    }

    if (state_ == State::Playing)
    {
        step(stickUp, dt);
    }
    return false;
}

void DinoGame::step(float stickUp, float dt)
{
    const Profile &profile = kProfiles[difficulty_];
    const bool wantJump = stickUp > kStickThreshold;
    const bool wantDuck = stickUp < -kStickThreshold;

    if (onGround_)
    {
        ducking_ = wantDuck;
        if (wantJump)
        {
            velocity_ = kJumpVelocity;
            onGround_ = false;
            ducking_ = false;
        }
    }
    else
    {
        ducking_ = false;
        const float gravity = kGravity + (wantDuck ? kFastFallExtra : 0.0f);
        velocity_ -= gravity * dt;
        heightPx_ += velocity_ * dt;
        if (heightPx_ <= 0.0f)
        {
            heightPx_ = 0.0f;
            velocity_ = 0.0f;
            onGround_ = true;
        }
    }

    // The game gets faster the longer it runs.
    elapsed_ += dt;
    speed_ = profile.startSpeed + (profile.rampPerSecond * elapsed_);
    if (speed_ > profile.maxSpeed)
    {
        speed_ = profile.maxSpeed;
    }
    score_ += speed_ * dt * kScorePerPixel;

    for (Obstacle &obstacle : obstacles_)
    {
        if (!obstacle.active)
        {
            continue;
        }
        obstacle.x -= speed_ * dt;
        if ((obstacle.x + obstacle.w) < 0.0f)
        {
            obstacle.active = false;
        }
    }

    distanceSinceSpawn_ += speed_ * dt;
    if (distanceSinceSpawn_ >= nextGapPx_)
    {
        spawnObstacle();
    }

    if (collides())
    {
        render();
        showGameOver();
        return;
    }
    render();
}

void DinoGame::spawnObstacle()
{
    const Profile &profile = kProfiles[difficulty_];

    Obstacle *slot = nullptr;
    for (Obstacle &obstacle : obstacles_)
    {
        if (!obstacle.active)
        {
            slot = &obstacle;
            break;
        }
    }
    if (slot == nullptr)
    {
        distanceSinceSpawn_ = 0.0f;
        return;
    }

    const uint32_t scoreNow = static_cast<uint32_t>(score_);
    int birdChance = 0;
    if (scoreNow >= profile.birdsFromScore)
    {
        birdChance = 25 + static_cast<int>(min<uint32_t>(25U, (scoreNow - profile.birdsFromScore) / 40U));
    }

    slot->active = true;
    slot->x = static_cast<float>(kScreenWidth);
    if (random(0, 100) < birdChance)
    {
        // Low birds must be ducked; high birds can be walked under but punish a jump.
        slot->bird = true;
        slot->w = 30;
        slot->h = 14;
        slot->y = (random(0, 100) < 60) ? (kGroundY - 34) : (kGroundY - 70);
        slot->cacti = 1;
    }
    else
    {
        slot->bird = false;
        slot->cacti = static_cast<int16_t>(random(1, profile.maxCactiGroup + 1));
        slot->w = static_cast<int16_t>((slot->cacti * 20) + ((slot->cacti - 1) * 6));
        slot->h = static_cast<int16_t>(random(28, 45));
        slot->y = static_cast<int16_t>(kGroundY - slot->h);
    }

    // Spacing shrinks a little as the run goes on, but never below what a jump needs.
    float gapScale = 1.0f - (elapsed_ / 180.0f);
    if (gapScale < 0.8f)
    {
        gapScale = 0.8f;
    }
    const float extra = static_cast<float>(random(0, 80)) / 100.0f;
    nextGapPx_ = speed_ * ((profile.gapSeconds * gapScale) + extra) + slot->w;
    distanceSinceSpawn_ = 0.0f;
}

bool DinoGame::collides() const
{
    const int16_t bottom = static_cast<int16_t>(kGroundY - heightPx_);
    int16_t px;
    int16_t py;
    int16_t pw;
    int16_t ph;
    if (ducking_)
    {
        px = kPlayerX + 3;
        pw = kDuckW - 6;
        py = static_cast<int16_t>(bottom - kDuckH + 3);
        ph = kDuckH - 5;
    }
    else
    {
        px = kPlayerX + 5;
        pw = kStandW - 10;
        py = static_cast<int16_t>(bottom - kStandH + 3);
        ph = kStandH - 5;
    }

    for (const Obstacle &obstacle : obstacles_)
    {
        if (!obstacle.active)
        {
            continue;
        }
        if (overlaps(px, py, pw, ph, static_cast<int16_t>(obstacle.x) + 2, obstacle.y + 2, obstacle.w - 4, obstacle.h - 4))
        {
            return true;
        }
    }
    return false;
}

void DinoGame::drawHud()
{
    const uint32_t scoreNow = static_cast<uint32_t>(score_);
    const uint32_t high = (scoreNow > high_[difficulty_]) ? scoreNow : high_[difficulty_];

    char left[20];
    char right[20];
    snprintf(left, sizeof(left), "SCORE %05lu", static_cast<unsigned long>(scoreNow));
    snprintf(right, sizeof(right), "HI %05lu", static_cast<unsigned long>(high));

    tft_->fillRect(0, 0, kScreenWidth, 24, ST77XX_BLACK);
    tft_->setTextSize(2);
    tft_->setTextColor(ST77XX_WHITE);
    tft_->setCursor(4, 4);
    tft_->print(left);
    tft_->setTextColor(0xBDF7);
    tft_->setCursor(kScreenWidth - (static_cast<int16_t>(strlen(right)) * 12) - 4, 4);
    tft_->print(right);

    drawnScore_ = static_cast<int32_t>(scoreNow);
    drawnHigh_ = high;
}

void DinoGame::render()
{
    const uint8_t frame = static_cast<uint8_t>(static_cast<int>(elapsed_ * 8.0f) & 1);

    for (Obstacle &obstacle : obstacles_)
    {
        if (obstacle.drawn)
        {
            tft_->fillRect(obstacle.drawnX, obstacle.drawnY, obstacle.drawnW, obstacle.drawnH, ST77XX_BLACK);
            obstacle.drawn = false;
        }
        if (obstacle.active)
        {
            drawObstacle(obstacle, frame);
            obstacle.drawn = true;
            obstacle.drawnX = static_cast<int16_t>(obstacle.x);
            obstacle.drawnY = obstacle.y;
            obstacle.drawnW = obstacle.w;
            obstacle.drawnH = obstacle.h;
        }
    }

    const int16_t width = ducking_ ? kDuckW : kStandW;
    const int16_t height = ducking_ ? kDuckH : kStandH;
    const int16_t top = static_cast<int16_t>(kGroundY - heightPx_ - height);
    const uint8_t runFrame = onGround_ ? static_cast<uint8_t>(static_cast<int>(elapsed_ * 10.0f) & 1) : 0;
    const int16_t pose = static_cast<int16_t>((ducking_ ? 2 : 0) + runFrame);

    if (!playerDrawn_ || top != drawnPlayerY_ || width != drawnPlayerW_ || pose != drawnPlayerPose_)
    {
        if (playerDrawn_)
        {
            tft_->fillRect(drawnPlayerX_, drawnPlayerY_, drawnPlayerW_, drawnPlayerH_, ST77XX_BLACK);
        }
        drawCharacter(kPlayerX, top, character_, ducking_, runFrame);
        playerDrawn_ = true;
        drawnPlayerX_ = kPlayerX;
        drawnPlayerY_ = top;
        drawnPlayerW_ = width;
        drawnPlayerH_ = height;
        drawnPlayerPose_ = pose;
    }

    const uint32_t scoreNow = static_cast<uint32_t>(score_);
    const uint32_t high = (scoreNow > high_[difficulty_]) ? scoreNow : high_[difficulty_];
    if (static_cast<int32_t>(scoreNow) != drawnScore_ || high != drawnHigh_)
    {
        drawHud();
    }
}

void DinoGame::drawObstacle(const Obstacle &obstacle, uint8_t frame)
{
    const int16_t x = static_cast<int16_t>(obstacle.x);
    const int16_t y = obstacle.y;

    if (obstacle.bird)
    {
        tft_->fillRect(x + 4, y + 5, 20, 6, kBirdColor);
        tft_->fillRect(x + 22, y + 4, 6, 5, kBirdColor);
        tft_->fillRect(x + 27, y + 6, 3, 2, ST77XX_ORANGE);
        tft_->fillRect(x + 24, y + 5, 2, 2, ST77XX_BLACK);
        if (frame == 0)
        {
            tft_->fillRect(x + 8, y, 10, 5, kBirdColor);
        }
        else
        {
            tft_->fillRect(x + 8, y + 11, 10, 3, kBirdColor);
        }
        return;
    }

    for (int16_t i = 0; i < obstacle.cacti; ++i)
    {
        const int16_t cx = static_cast<int16_t>(x + (i * 26));
        tft_->fillRect(cx + 7, y, 6, obstacle.h, kCactusColor);
        tft_->fillRect(cx, y + (obstacle.h / 3), 7, 4, kCactusColor);
        tft_->fillRect(cx, y + (obstacle.h / 3) - 8, 4, 12, kCactusColor);
        tft_->fillRect(cx + 13, y + (obstacle.h / 2), 7, 4, kCactusColor);
        tft_->fillRect(cx + 16, y + (obstacle.h / 2) - 8, 4, 12, kCactusColor);
    }
}

void DinoGame::drawCharacterPreview(int16_t x, int16_t y, uint8_t character)
{
    drawCharacter(x, y, character, false, 0);
}

// Draws one character inside its box: 24 x 32 standing or 32 x 16 ducking, top-left at (x, y).
void DinoGame::drawCharacter(int16_t x, int16_t y, uint8_t character, bool ducking, uint8_t frame)
{
    Adafruit_ST7789 &d = *tft_;

    if (character == 0)
    {
        const uint16_t c = ST77XX_GREEN;
        if (!ducking)
        {
            d.fillRect(x + 4, y + 10, 14, 14, c);
            d.fillRect(x + 10, y, 14, 12, c);
            d.fillRect(x + 19, y + 3, 3, 3, ST77XX_BLACK);
            d.fillRect(x, y + 16, 6, 5, c);
            if (frame == 0)
            {
                d.fillRect(x + 6, y + 24, 4, 8, c);
                d.fillRect(x + 13, y + 28, 4, 4, c);
            }
            else
            {
                d.fillRect(x + 6, y + 28, 4, 4, c);
                d.fillRect(x + 13, y + 24, 4, 8, c);
            }
        }
        else
        {
            d.fillRect(x, y + 4, 22, 8, c);
            d.fillRect(x + 20, y, 12, 9, c);
            d.fillRect(x + 27, y + 2, 2, 2, ST77XX_BLACK);
            d.fillRect((frame == 0) ? (x + 4) : (x + 14), y + 12, 4, 4, c);
        }
    }
    else if (character == 1)
    {
        if (!ducking)
        {
            d.fillRect(x + 2, y + 8, 20, 16, ST77XX_WHITE);
            d.fillRect(x + 8, y, 8, 8, ST77XX_YELLOW);
            d.fillRect(x + 10, y + 2, 4, 3, ST77XX_BLACK);
            d.fillRect(x + 11, y + 14, 2, 2, (frame == 0) ? ST77XX_RED : ST77XX_BLACK);
            d.fillCircle(x + 7, y + 26, 5, kWheelColor);
            d.fillCircle(x + 17, y + 26, 5, kWheelColor);
        }
        else
        {
            d.fillRect(x, y + 2, 32, 10, ST77XX_WHITE);
            d.fillRect(x + 13, y, 6, 3, ST77XX_YELLOW);
            d.fillRect(x + 15, y + 6, 2, 2, (frame == 0) ? ST77XX_RED : ST77XX_BLACK);
            d.fillCircle(x + 8, y + 12, 3, kWheelColor);
            d.fillCircle(x + 24, y + 12, 3, kWheelColor);
        }
    }
    else
    {
        const uint16_t c = ST77XX_ORANGE;
        if (!ducking)
        {
            d.fillRect(x + 4, y + 12, 16, 12, c);
            d.fillRect(x + 6, y + 2, 12, 10, c);
            d.fillRect(x + 6, y, 3, 3, c);
            d.fillRect(x + 15, y, 3, 3, c);
            d.fillRect(x + 9, y + 5, 2, 2, ST77XX_BLACK);
            d.fillRect(x + 14, y + 5, 2, 2, ST77XX_BLACK);
            d.fillRect(x + 20, y + 10, 4, 14, c);
            if (frame == 0)
            {
                d.fillRect(x + 6, y + 24, 4, 8, c);
                d.fillRect(x + 14, y + 28, 4, 4, c);
            }
            else
            {
                d.fillRect(x + 6, y + 28, 4, 4, c);
                d.fillRect(x + 14, y + 24, 4, 8, c);
            }
        }
        else
        {
            d.fillRect(x, y + 4, 24, 10, c);
            d.fillRect(x + 20, y + 2, 10, 10, c);
            d.fillRect(x + 20, y, 3, 3, c);
            d.fillRect(x + 27, y, 3, 3, c);
            d.fillRect(x + 24, y + 5, 2, 2, ST77XX_BLACK);
            d.fillRect((frame == 0) ? (x + 3) : (x + 15), y + 14, 4, 2, c);
        }
    }
}

void DinoGame::showGameOver()
{
    state_ = State::GameOver;
    ++deaths_;

    const uint32_t finalScore = static_cast<uint32_t>(score_);
    const bool newRecord = finalScore > high_[difficulty_];
    if (newRecord)
    {
        high_[difficulty_] = finalScore;
    }
    saveRecords();

    Adafruit_ST7789 &d = *tft_;
    d.fillRect(40, 56, 240, 128, ST77XX_BLACK);
    d.drawRect(40, 56, 240, 128, ST77XX_WHITE);

    auto centered = [&](const char *text, uint8_t size, uint16_t color, int16_t cy)
    {
        int16_t x1;
        int16_t y1;
        uint16_t w;
        uint16_t h;
        d.setTextSize(size);
        d.setTextColor(color);
        d.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        d.setCursor((kScreenWidth - static_cast<int16_t>(w)) / 2 - x1, cy - static_cast<int16_t>(h) / 2 - y1);
        d.print(text);
    };

    char line[32];
    centered(tr(TextKey::GameOver, language_), 4, ST77XX_RED, 84);
    snprintf(line, sizeof(line), "%s %lu", tr(TextKey::Score, language_), static_cast<unsigned long>(finalScore));
    centered(line, 2, ST77XX_WHITE, 116);
    if (newRecord)
    {
        snprintf(line, sizeof(line), "%s", tr(TextKey::NewBest, language_));
    }
    else
    {
        snprintf(line, sizeof(line), "%s %lu", tr(TextKey::Best, language_), static_cast<unsigned long>(high_[difficulty_]));
    }
    centered(line, 2, newRecord ? ST77XX_GREEN : 0xBDF7, 138);
    centered(tr(TextKey::PressRetry, language_), 2, ST77XX_YELLOW, 160);
    centered(tr(TextKey::HoldMenu, language_), 1, 0xBDF7, 176);
}
