#pragma once
#include "core/types.hpp"
#include <cstdint>
#include <vector>

enum class NavDir : uint8_t { None = 0, Up, Down, Left, Right };

enum class GameAction : uint8_t {
    Attack = 0,
    Secondary,
    Dodge,
    Interact,
    Drop,
    PrevSlot,
    NextSlot,
    Map,
    Pause
};

struct PlayerInputSample {
    float moveX = 0.0f;
    float moveY = 0.0f;
    float aimX = 0.0f;
    float aimY = 0.0f;
    bool aimActive = false;

    bool attackDown = false;
    bool attackHeld = false;
    bool secondaryDown = false;
    bool dodgeDown = false;
    bool interactDown = false;
    bool dropDown = false;
    bool prevSlotDown = false;
    bool nextSlotDown = false;
    bool mapDown = false;
    bool pauseDown = false;
};

struct MenuInputState {
    NavDir nav = NavDir::None;
    bool select = false;
    bool back = false;
    bool prevTab = false;
    bool nextTab = false;
    bool openChat = false;
    bool pointerValid = false;
    float pointerX = 180.0f;
    float pointerY = 135.0f;
    bool pointerClick = false; // front touch: the frame the finger goes down
};

class InputManager {
public:
    void init();
    void shutdown();
    void poll(float deltaMs);

    const MenuInputState& menu() const { return menu_; }

    // Layout used by the solo / online player: the saved preference (ControlScheme) on the first controller
    ControlScheme activeScheme() const;
    int activeDeviceChannel() const { return 0; }

    PlayerInputSample samplePlayer(ControlScheme scheme, int channel) const;
    PlayerInputSample sampleSoloPlayer() const;

    // For the local co-op party menu: detect any controller pressing a button that is not already claimed
    struct JoinCandidate {
        bool found = false;
        ControlScheme scheme = ControlScheme::TwinStick;
        int channel = 0;
    };
    JoinCandidate pollJoinCandidate(const std::vector<std::pair<ControlScheme, int>>& usedDevices) const;

    // Horizontal nav for local co-op card skin cycling
    int pollChannelHorizontalNav(ControlScheme scheme, int channel) const;
    bool pollChannelSwitchScheme(ControlScheme scheme, int channel) const;
    bool pollChannelStart(ControlScheme scheme, int channel) const;

    bool isPadConnected(int ch) const { return ch >= 0 && ch < MAX_PADS && pads_[ch].present; }

    // Phaser's PlayStation glyph key and short label for a given layout + action
    static const char* iconForAction(ControlScheme scheme, GameAction act);
    static const char* actionText(ControlScheme scheme, GameAction act);
    static const char* schemeLabel(ControlScheme scheme);
    static const char* schemeDescription(ControlScheme scheme);
    static bool movesWithRightStick(ControlScheme scheme);
    // Glyph of the layout's main attack button (iconForAction(Attack) returns the extra Square alternative where there is one)
    static const char* attackPrimaryIcon(ControlScheme scheme);
    static bool hasAltAttack(ControlScheme scheme);

    uint32_t rawJitter() const;

private:
    static constexpr int MAX_PADS = 4;

    // Buttons are SceCtrl bits; L2/R2 come from the PS TV's controllers or, on the handheld, from the rear touch pad halves
    struct Pad {
        bool present = false;
        uint32_t held = 0;
        uint32_t down = 0;
        float lx = 0.0f, ly = 0.0f; // sticks, y down positive
        float rx = 0.0f, ry = 0.0f;
    };

    const Pad* padFor(int channel) const;
    void pollPad(int ch);

    MenuInputState menu_;
    Pad pads_[MAX_PADS];
    bool padsUsePortZero_ = true;
    bool touchWasDown_ = false;

    NavDir lastNav_ = NavDir::None;
    float navRepeatMs_ = 0.0f;

    // Horizontal nav edge tracking per controller
    mutable int lastHNav_[MAX_PADS] = {};
};

extern InputManager g_input;
extern std::vector<LocalPlayerConfig> g_localCoopPlayers;
extern bool g_localCoopActive;
