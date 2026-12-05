// SampleTitleScreenScript.h
// Declares SampleTitleScreenScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <DirectXMath.h>
#include <string>

class UIButton;
class UISprite;
class UIText;

// Title-screen front end over a scene canvas (e.g. testbed scene_football_title.json, with
// SamplePenaltyDirectorScript playing the penalty loop behind it). Put it on an empty
// object; it drives canvas elements found by name (missing ones are skipped):
//
//   logo (sprite)          slides in from the left and fades in, then breathes slightly
//   liveBug (sprite)       corner "LIVE" bug, pulses
//   pressStart (text) +    "PRESS START" blinking over its band until Enter / Space /
//   pressStartBand (sprite) pad A / Start / a click opens the menu
//   buttons (3 buttons)    Start / Options / Quit: slide in one after another; up / down
//                          (W / S, D-pad) or the mouse picks one, Enter / Space / pad A /
//                          a click confirms, Esc / Backspace / pad B goes back. The script
//                          colours the selected button itself (the canvas has no keyboard
//                          selection look), so give the buttons no onClick action.
//   chevron (sprite)       points at the selected button
//   hint (text)            control hints while the menu is open, or a short message
//   kickoff (text)         flashed after Start
//
// Start is a demo: an RGB burst (ScriptApi_PostFX_Burst), the button flashes, "kickoff"
// shows, then the title returns to PRESS START. Options shows optionsMessage. Quit calls
// ScriptApi_RequestExitGame. Animation runs on real time, so slow motion in the scene
// does not slow the menu. Idle in the menu for idleSeconds goes back to PRESS START.
// Touches the canvas: not parallel-safe.
class SampleTitleScreenScript : public Script {
public:
#define SAMPLE_TITLE_SCREEN_FIELDS(X) \
    X(std::string, logo, std::string("Logo")) \
    X(std::string, liveBug, std::string("LiveBug")) \
    X(std::string, pressStart, std::string("PressStart")) \
    X(std::string, pressStartBand, std::string("PressStartBand")) \
    X(std::string, startButton, std::string("StartButton")) \
    X(std::string, optionsButton, std::string("OptionsButton")) \
    X(std::string, quitButton, std::string("QuitButton")) \
    X(std::string, chevron, std::string("SelectChevron")) \
    X(std::string, hint, std::string("MenuHint")) \
    X(std::string, kickoff, std::string("KickoffText")) \
    X(std::string, hintText, std::string("UP / DOWN  SELECT     ENTER  CONFIRM     ESC  BACK")) \
    X(std::string, optionsMessage, std::string("OPTIONS  -  COMING SOON")) \
    X(float, introSeconds, 0.9f) \
    X(float, logoSlide, 160.0f) \
    X(float, blinkPeriod, 1.2f) \
    X(float, buttonSlide, 520.0f) \
    X(float, buttonSlideSeconds, 0.35f) \
    X(float, buttonStagger, 0.08f) \
    X(float, confirmSeconds, 1.6f) \
    X(float, idleSeconds, 20.0f) \
    X(float, confirmRgbShift, 0.02f) \
    X(float, normalR, 0.06f) X(float, normalG, 0.12f) X(float, normalB, 0.30f) X(float, normalA, 0.88f) \
    X(float, selectedR, 1.0f) X(float, selectedG, 0.50f) X(float, selectedB, 0.08f) X(float, selectedA, 1.0f)

    SAMPLE_TITLE_SCREEN_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_TITLE_SCREEN_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    enum class State { Resolve, Attract, Menu, Confirm };
    static constexpr int kButtonCount = 3;

    bool Resolve();
    void Enter(State state);
    void Activate(int index);
    void UpdateAttract();
    void UpdateMenu();
    void UpdateConfirm();
    void UpdateLogo();
    void LayoutButtons(bool visible, float slideTime);
    void SetHint(const std::string& text, float alpha);

    // Input edges (keyboard, pad 0, mouse).
    void PollInput();
    bool m_confirm = false;
    bool m_back = false;
    int m_move = 0;
    bool m_click = false;
    bool m_padA = false, m_padB = false, m_padStart = false, m_padUp = false, m_padDown = false;
    bool m_mouseDown = false;

    UISprite* m_logo = nullptr;
    UISprite* m_liveBug = nullptr;
    UIText* m_pressStart = nullptr;
    UISprite* m_pressStartBand = nullptr;
    UIButton* m_buttons[kButtonCount] = {};
    UISprite* m_chevron = nullptr;
    UIText* m_hint = nullptr;
    UIText* m_kickoff = nullptr;

    DirectX::XMFLOAT2 m_logoPos{};
    DirectX::XMFLOAT2 m_logoSize{};
    DirectX::XMFLOAT2 m_buttonPos[kButtonCount] = {};
    DirectX::XMFLOAT2 m_chevronPos{};
    float m_pressStartAlpha = 1.0f;
    float m_bandAlpha = 1.0f;

    State m_state = State::Resolve;
    double m_lastReal = -1.0;
    float m_time = 0.0f;       // real seconds since the script started
    float m_stateTime = 0.0f;  // real seconds in the current state
    float m_idle = 0.0f;
    float m_messageTime = -1.0f;
    int m_selected = 0;
    int m_lastHovered = -1;
    int m_confirmed = -1;
};
