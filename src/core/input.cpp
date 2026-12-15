#include "core/input.hpp"
#include "core/save.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <psp2/ctrl.h>
#include <psp2/touch.h>

InputManager g_input;
std::vector<LocalPlayerConfig> g_localCoopPlayers;
bool g_localCoopActive = false;

namespace {

constexpr float STICK_DEADZONE = 0.22f;
constexpr float AIM_DEADZONE = 0.25f;
constexpr float NAV_THRESHOLD = 0.55f;

// Phaser's GamepadButtonId (Xbox naming) mapped onto the Vita's face buttons by position
enum Btn : int { A, B, X, Y, LB, RB, LT, RT, BACK, START, BTN_COUNT };

constexpr uint32_t BTN_BITS[BTN_COUNT] = {
    SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE,
    SCE_CTRL_L1, SCE_CTRL_R1, SCE_CTRL_L2, SCE_CTRL_R2, SCE_CTRL_SELECT, SCE_CTRL_START
};

constexpr uint32_t DPAD_UP = SCE_CTRL_UP;
constexpr uint32_t DPAD_DOWN = SCE_CTRL_DOWN;
constexpr uint32_t DPAD_LEFT = SCE_CTRL_LEFT;
constexpr uint32_t DPAD_RIGHT = SCE_CTRL_RIGHT;

// InputSystem.ts GAMEPAD_LAYOUTS
struct Layout {
    const char* name;
    const char* description;
    bool moveRight; // true: the right stick moves and the left one aims
    Btn attack, altAttack, secondary, dodge, interact, drop, prevSlot, nextSlot, map, pause;
    bool hasAltAttack;
};

const Layout LAYOUTS[3] = {
    { "TWIN-STICK", "L-Stick Move, R-Stick Aim, R2/Square Attack", false, RT, X, LT, B, A, Y, LB, RB, BACK, START, true },
    { "BUMPER",     "L-Stick Move, R-Stick Aim, R1/L1 Attack",     false, RB, X, Y,  LB, A, X, LT, RT, BACK, START, false },
    { "SOUTHPAW",   "R-Stick Move, L-Stick Aim, L2/Square Attack", true,  LT, X, RT, B, A, Y, LB, RB, BACK, START, true },
};

const Layout& layoutFor(ControlScheme s) {
    int i = static_cast<int>(s);
    return LAYOUTS[(i < 0 || i > 2) ? 0 : i];
}

// Radial dead zone; (x, y) in, y already pointing down.
void applyDeadzone(float x, float y, float deadzone, float& outX, float& outY) {
    float mag = std::hypot(x, y);
    if (mag < deadzone) {
        outX = 0.0f;
        outY = 0.0f;
        return;
    }
    if (mag > 1.0f) {
        x /= mag;
        y /= mag;
    }
    outX = x;
    outY = y;
}

float stickAxis(uint8_t v) {
    return std::max(-1.0f, std::min(1.0f, (static_cast<float>(v) - 128.0f) / 127.0f));
}

NavDir navFromPad(uint32_t held, float lx, float ly) {
    if (held & DPAD_UP) return NavDir::Up;
    if (held & DPAD_DOWN) return NavDir::Down;
    if (held & DPAD_LEFT) return NavDir::Left;
    if (held & DPAD_RIGHT) return NavDir::Right;
    float cx = 0.0f, cy = 0.0f;
    applyDeadzone(lx, ly, NAV_THRESHOLD, cx, cy);
    if (cy < -NAV_THRESHOLD) return NavDir::Up;
    if (cy > NAV_THRESHOLD) return NavDir::Down;
    if (cx < -NAV_THRESHOLD) return NavDir::Left;
    if (cx > NAV_THRESHOLD) return NavDir::Right;
    return NavDir::None;
}

} // namespace

void InputManager::init() {
    sceCtrlSetSamplingModeExt(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
}

void InputManager::shutdown() {
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_STOP);
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_STOP);
}

ControlScheme InputManager::activeScheme() const {
    int p = g_save.settings().preferredScheme;
    return static_cast<ControlScheme>(std::max(0, std::min(2, p)));
}

uint32_t InputManager::rawJitter() const {
    uint32_t j = 0;
    for (int i = 0; i < MAX_PADS; ++i) {
        j ^= pads_[i].held << i;
        j ^= static_cast<uint32_t>(pads_[i].lx * 1000.0f);
        j ^= static_cast<uint32_t>(pads_[i].ry * 1000.0f) << 12;
    }
    return j;
}

const InputManager::Pad* InputManager::padFor(int channel) const {
    if (channel < 0 || channel >= MAX_PADS || !pads_[channel].present) return nullptr;
    return &pads_[channel];
}

void InputManager::pollPad(int ch) {
    Pad& p = pads_[ch];
    const int port = padsUsePortZero_ ? 0 : ch + 1;
    if (padsUsePortZero_ && ch != 0) {
        p = Pad{};
        return;
    }

    SceCtrlData d = {};
    if (sceCtrlPeekBufferPositiveExt2(port, &d, 1) <= 0) {
        p = Pad{};
        return;
    }
    uint32_t held = d.buttons & ~static_cast<uint32_t>(SCE_CTRL_INTERCEPTED);

    // Handheld: the rear touch pad stands in for the missing L2 / R2 triggers (left half = L2, right half = R2)
    if (padsUsePortZero_) {
        SceTouchData t = {};
        if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) > 0) {
            for (unsigned i = 0; i < t.reportNum; ++i) {
                held |= (t.report[i].x < 960) ? SCE_CTRL_L2 : SCE_CTRL_R2;
            }
        }
    }

    p.present = true;
    p.down = held & ~p.held;
    p.held = held;
    p.lx = stickAxis(d.lx);
    p.ly = stickAxis(d.ly);
    p.rx = stickAxis(d.rx);
    p.ry = stickAxis(d.ry);
}

void InputManager::poll(float deltaMs) {
    SceCtrlPortInfo info = {};
    padsUsePortZero_ = true;
    if (sceCtrlGetControllerPortInfo(&info) >= 0) {
        for (int i = 1; i < 5; ++i) {
            if (info.port[i] != SCE_CTRL_TYPE_UNPAIRED) padsUsePortZero_ = false;
        }
    }
    for (int ch = 0; ch < MAX_PADS; ++ch) {
        if (!padsUsePortZero_ && info.port[ch + 1] == SCE_CTRL_TYPE_UNPAIRED) {
            pads_[ch] = Pad{};
            continue;
        }
        pollPad(ch);
    }

    // Menu navigation & buttons across all connected controllers
    menu_ = MenuInputState{};
    NavDir rawNav = NavDir::None;
    for (const Pad& p : pads_) {
        if (!p.present) continue;
        if (rawNav == NavDir::None) rawNav = navFromPad(p.held, p.lx, p.ly);
        if (p.down & SCE_CTRL_CROSS) menu_.select = true;
        if (p.down & SCE_CTRL_CIRCLE) menu_.back = true;
        if (p.down & SCE_CTRL_L1) menu_.prevTab = true;
        if (p.down & SCE_CTRL_R1) menu_.nextTab = true;
        if (p.down & SCE_CTRL_SQUARE) menu_.openChat = true;
    }

    // Front touch panel -> logical 480x270 view (surface has a 1px row above)
    {
        SceTouchData t = {};
        bool down = false;
        if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) > 0 && t.reportNum > 0) {
            down = true;
            menu_.pointerValid = true;
            menu_.pointerX = static_cast<float>(t.report[0].x) * (960.0f / 1920.0f) * 0.5f;
            menu_.pointerY = static_cast<float>(t.report[0].y) * (544.0f / 1088.0f) * 0.5f - 1.0f;
            if (!touchWasDown_) menu_.pointerClick = true;
        }
        touchWasDown_ = down;
    }

    if (rawNav != NavDir::None) {
        if (rawNav != lastNav_) {
            lastNav_ = rawNav;
            navRepeatMs_ = 280.0f;
            menu_.nav = rawNav;
        } else {
            navRepeatMs_ -= deltaMs;
            if (navRepeatMs_ <= 0.0f) {
                navRepeatMs_ = 130.0f;
                menu_.nav = rawNav;
            }
        }
    } else {
        lastNav_ = NavDir::None;
        navRepeatMs_ = 0.0f;
    }
}

PlayerInputSample InputManager::samplePlayer(ControlScheme scheme, int channel) const {
    PlayerInputSample s;
    const Pad* p = padFor(channel);
    if (!p) return s;
    const Layout& L = layoutFor(scheme);

    const float mx = L.moveRight ? p->rx : p->lx, my = L.moveRight ? p->ry : p->ly;
    const float ax = L.moveRight ? p->lx : p->rx, ay = L.moveRight ? p->ly : p->ry;
    applyDeadzone(mx, my, STICK_DEADZONE, s.moveX, s.moveY);
    applyDeadzone(ax, ay, AIM_DEADZONE, s.aimX, s.aimY);
    s.aimActive = (std::hypot(s.aimX, s.aimY) > 0.0f);
    // D-pad movement fallback if the move stick is neutral (matches InputSystem.ts)
    if (s.moveX == 0.0f && s.moveY == 0.0f) {
        if (p->held & DPAD_LEFT)  s.moveX -= 1.0f;
        if (p->held & DPAD_RIGHT) s.moveX += 1.0f;
        if (p->held & DPAD_UP)    s.moveY -= 1.0f;
        if (p->held & DPAD_DOWN)  s.moveY += 1.0f;
        float mm = std::hypot(s.moveX, s.moveY);
        if (mm > 1.0f) { s.moveX /= mm; s.moveY /= mm; }
    }

    const uint32_t atk = BTN_BITS[L.attack] | (L.hasAltAttack ? BTN_BITS[L.altAttack] : 0u);
    s.attackDown    = (p->down & atk) != 0;
    s.attackHeld    = (p->held & atk) != 0;
    s.secondaryDown = (p->down & BTN_BITS[L.secondary]) != 0;
    s.dodgeDown     = (p->down & BTN_BITS[L.dodge]) != 0;
    s.interactDown  = (p->down & BTN_BITS[L.interact]) != 0;
    s.dropDown      = (p->down & BTN_BITS[L.drop]) != 0;
    s.prevSlotDown  = (p->down & BTN_BITS[L.prevSlot]) != 0;
    s.nextSlotDown  = (p->down & BTN_BITS[L.nextSlot]) != 0;
    s.mapDown       = (p->down & BTN_BITS[L.map]) != 0;
    s.pauseDown     = (p->down & BTN_BITS[L.pause]) != 0;
    return s;
}

PlayerInputSample InputManager::sampleSoloPlayer() const {
    // Solo and online play use the first connected controller
    for (int ch = 0; ch < MAX_PADS; ++ch) {
        if (pads_[ch].present) return samplePlayer(activeScheme(), ch);
    }
    return PlayerInputSample{};
}

InputManager::JoinCandidate InputManager::pollJoinCandidate(const std::vector<std::pair<ControlScheme, int>>& usedDevices) const {
    for (int ch = 0; ch < MAX_PADS; ++ch) {
        const Pad& p = pads_[ch];
        if (!p.present || !(p.down & (SCE_CTRL_CROSS | SCE_CTRL_START))) continue;
        bool used = false;
        for (const auto& u : usedDevices) used = used || (u.second == ch);
        if (!used) return { true, activeScheme(), ch };
    }
    return {};
}

int InputManager::pollChannelHorizontalNav(ControlScheme, int channel) const {
    const Pad* p = padFor(channel);
    if (!p) return 0;
    NavDir n = navFromPad(p->held, p->lx, p->ly);
    int dir = (n == NavDir::Left) ? -1 : (n == NavDir::Right ? 1 : 0);
    int prev = lastHNav_[channel];
    lastHNav_[channel] = dir;
    return (dir != 0 && prev == 0) ? dir : 0;
}

bool InputManager::pollChannelSwitchScheme(ControlScheme, int channel) const {
    const Pad* p = padFor(channel);
    return p && (p->down & (SCE_CTRL_SQUARE | SCE_CTRL_TRIANGLE)) != 0;
}

bool InputManager::pollChannelStart(ControlScheme, int channel) const {
    const Pad* p = padFor(channel);
    return p && (p->down & SCE_CTRL_START) != 0;
}

const char* InputManager::iconForAction(ControlScheme scheme, GameAction act) {
    const Layout& L = layoutFor(scheme);
    Btn b = L.attack;
    switch (act) {
        case GameAction::Attack:    b = L.hasAltAttack ? L.altAttack : L.attack; break;
        case GameAction::Secondary: b = L.secondary; break;
        case GameAction::Dodge:     b = L.dodge; break;
        case GameAction::Interact:  b = L.interact; break;
        case GameAction::Drop:      b = L.drop; break;
        case GameAction::PrevSlot:  b = L.prevSlot; break;
        case GameAction::NextSlot:  b = L.nextSlot; break;
        case GameAction::Map:       b = L.map; break;
        case GameAction::Pause:     b = L.pause; break;
    }
    switch (b) {
        case A:     return "ps_cross";
        case B:     return "ps_circle";
        case X:     return "ps_square";
        case Y:     return "ps_triangle";
        case LB:    return "ps_l1";
        case RB:    return "ps_r1";
        case LT:    return "ps_l2";
        case RT:    return "ps_r2";
        case BACK:  return "ps_back";
        case START: return "ps_start";
        default:    return "ps_cross";
    }
}

const char* InputManager::actionText(ControlScheme scheme, GameAction act) {
    const Layout& L = layoutFor(scheme);
    Btn b = L.attack;
    switch (act) {
        case GameAction::Attack:    b = L.hasAltAttack ? L.altAttack : L.attack; break;
        case GameAction::Secondary: b = L.secondary; break;
        case GameAction::Dodge:     b = L.dodge; break;
        case GameAction::Interact:  b = L.interact; break;
        case GameAction::Drop:      b = L.drop; break;
        case GameAction::PrevSlot:  b = L.prevSlot; break;
        case GameAction::NextSlot:  b = L.nextSlot; break;
        case GameAction::Map:       b = L.map; break;
        case GameAction::Pause:     b = L.pause; break;
    }
    switch (b) {
        case A:     return "CROSS";
        case B:     return "CIRCLE";
        case X:     return "SQUARE";
        case Y:     return "TRIANGLE";
        case LB:    return "L";
        case RB:    return "R";
        case LT:    return "REAR L";
        case RT:    return "REAR R";
        case BACK:  return "SELECT";
        case START: return "START";
        default:    return "CROSS";
    }
}

const char* InputManager::schemeLabel(ControlScheme scheme) { return layoutFor(scheme).name; }
const char* InputManager::schemeDescription(ControlScheme scheme) { return layoutFor(scheme).description; }

bool InputManager::movesWithRightStick(ControlScheme scheme) { return layoutFor(scheme).moveRight; }
bool InputManager::hasAltAttack(ControlScheme scheme) { return layoutFor(scheme).hasAltAttack; }

const char* InputManager::attackPrimaryIcon(ControlScheme scheme) {
    switch (layoutFor(scheme).attack) {
        case A:     return "ps_cross";
        case B:     return "ps_circle";
        case X:     return "ps_square";
        case Y:     return "ps_triangle";
        case LB:    return "ps_l1";
        case RB:    return "ps_r1";
        case LT:    return "ps_l2";
        case RT:    return "ps_r2";
        case BACK:  return "ps_back";
        case START: return "ps_start";
        default:    return "ps_cross";
    }
}

