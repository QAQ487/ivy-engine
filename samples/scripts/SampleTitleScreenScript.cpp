// SampleTitleScreenScript.cpp
// Sample script: SampleTitleScreenScript implementation.

#include "SampleTitleScreenScript.h"
#include "SampleTitleScreenMath.h"

#include "engine/input/controller.h"
#include "engine/input/key_logger.h"
#include "engine/input/keyboard.h"
#include "engine/input/mouse.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"
#include "engine/ui/ui_button.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleTitleScreenScript)

namespace {

constexpr float kMessageSeconds = 2.0f;
constexpr float kChevronGap = 14.0f;     // design px between chevron and button
constexpr float kBreath = 0.012f;        // logo size pulse (fraction)

DirectX::XMFLOAT4 WithAlpha(DirectX::XMFLOAT4 c, float a) {
    c.w *= a;
    return c;
}

} // namespace

void SampleTitleScreenScript::OnCreate(engine::GameObject&) {
    m_state = State::Resolve;
    m_lastReal = -1.0;
    m_time = 0.0f;
    m_stateTime = 0.0f;
    m_idle = 0.0f;
    m_messageTime = -1.0f;
    m_selected = 0;
    m_confirmed = -1;
}

bool SampleTitleScreenScript::Resolve() {
    UICanvas* canvas = ScriptApi_SceneCanvasGetCanvas();
    if (!canvas)
        return false;
    auto find = [canvas](const std::string& name) -> UIElement* {
        return name.empty() ? nullptr : ScriptApi_UICanvasGetElement(*canvas, name.c_str());
    };
    m_logo = dynamic_cast<UISprite*>(find(logo));
    m_liveBug = dynamic_cast<UISprite*>(find(liveBug));
    m_pressStart = dynamic_cast<UIText*>(find(pressStart));
    m_pressStartBand = dynamic_cast<UISprite*>(find(pressStartBand));
    m_buttons[0] = dynamic_cast<UIButton*>(find(startButton));
    m_buttons[1] = dynamic_cast<UIButton*>(find(optionsButton));
    m_buttons[2] = dynamic_cast<UIButton*>(find(quitButton));
    m_chevron = dynamic_cast<UISprite*>(find(chevron));
    m_hint = dynamic_cast<UIText*>(find(hint));
    m_kickoff = dynamic_cast<UIText*>(find(kickoff));

    if (m_logo) {
        m_logoPos = m_logo->GetPosition();
        m_logoSize = {m_logo->GetWidth(), m_logo->GetHeight()};
    }
    for (int i = 0; i < kButtonCount; ++i)
        if (m_buttons[i])
            m_buttonPos[i] = m_buttons[i]->GetPosition();
    if (m_chevron)
        m_chevronPos = m_chevron->GetPosition();
    if (m_pressStart)
        m_pressStartAlpha = m_pressStart->GetColor().w;
    if (m_pressStartBand)
        m_bandAlpha = m_pressStartBand->GetColor().w;
    if (m_kickoff)
        m_kickoff->SetVisible(false);
    return true;
}

void SampleTitleScreenScript::PollInput() {
    const bool padA = Controller_IsPressed(ControllerButton::A, 0);
    const bool padB = Controller_IsPressed(ControllerButton::B, 0);
    const bool padStart = Controller_IsPressed(ControllerButton::Start, 0);
    const bool padUp = Controller_IsPressed(ControllerButton::DPadUp, 0);
    const bool padDown = Controller_IsPressed(ControllerButton::DPadDown, 0);
    const bool mouseDown = Mouse_IsLeftDown();

    m_confirm = KeyLogger_IsTrigger(KK_ENTER) || KeyLogger_IsTrigger(KK_SPACE)
        || (padA && !m_padA) || (padStart && !m_padStart);
    m_back = KeyLogger_IsTrigger(KK_ESCAPE) || KeyLogger_IsTrigger(KK_BACK) || (padB && !m_padB);
    m_move = 0;
    if (KeyLogger_IsTrigger(KK_UP) || KeyLogger_IsTrigger(KK_W) || (padUp && !m_padUp))
        m_move = -1;
    else if (KeyLogger_IsTrigger(KK_DOWN) || KeyLogger_IsTrigger(KK_S) || (padDown && !m_padDown))
        m_move = 1;
    m_click = m_mouseDown && !mouseDown; // released this frame

    m_padA = padA;
    m_padB = padB;
    m_padStart = padStart;
    m_padUp = padUp;
    m_padDown = padDown;
    m_mouseDown = mouseDown;
}

void SampleTitleScreenScript::Enter(State state) {
    m_state = state;
    m_stateTime = 0.0f;
    m_idle = 0.0f;
    if (state == State::Menu) {
        m_selected = 0;
        m_lastHovered = -1;
        m_messageTime = -1.0f;
    }
    if (state == State::Confirm && m_kickoff)
        m_kickoff->SetVisible(true);
    if (state == State::Attract) {
        m_confirmed = -1;
        if (m_kickoff)
            m_kickoff->SetVisible(false);
    }
}

void SampleTitleScreenScript::Activate(int index) {
    switch (index) {
    case 0: // Start: demo only, no scene switch
        m_confirmed = 0;
        ScriptApi_PostFX_Burst(confirmRgbShift, 0.6f);
        Enter(State::Confirm);
        break;
    case 1:
        m_messageTime = 0.0f;
        break;
    case 2:
        ScriptApi_RequestExitGame();
        break;
    default:
        break;
    }
}

void SampleTitleScreenScript::SetHint(const std::string& text, float alpha) {
    if (!m_hint)
        return;
    m_hint->SetVisible(alpha > 0.0f);
    m_hint->SetText(text);
    DirectX::XMFLOAT4 c = m_hint->GetColor();
    c.w = alpha;
    m_hint->SetColor(c);
}

void SampleTitleScreenScript::UpdateLogo() {
    const float intro = title_screen::Progress(m_time, 0.0f, introSeconds);
    const float ease = title_screen::EaseOutCubic(intro);
    if (m_logo) {
        const float breath = 1.0f + kBreath * std::sin(m_time * 1.6f) * ease;
        const float w = m_logoSize.x * breath;
        const float h = m_logoSize.y * breath;
        m_logo->SetSize(w, h);
        m_logo->SetPosition({m_logoPos.x - (w - m_logoSize.x) * 0.5f - logoSlide * (1.0f - ease),
                             m_logoPos.y - (h - m_logoSize.y) * 0.5f});
        DirectX::XMFLOAT4 c = m_logo->GetColor();
        c.w = ease;
        m_logo->SetColor(c);
    }
    if (m_liveBug) {
        DirectX::XMFLOAT4 c = m_liveBug->GetColor();
        c.w = ease * (0.8f + 0.2f * std::cos(m_time * 3.0f));
        m_liveBug->SetColor(c);
    }
    if (m_pressStartBand) {
        DirectX::XMFLOAT4 c = m_pressStartBand->GetColor();
        c.w = m_bandAlpha * title_screen::Progress(m_time, introSeconds * 0.5f, introSeconds * 0.5f);
        m_pressStartBand->SetColor(c);
    }
}

void SampleTitleScreenScript::LayoutButtons(bool visible, float slideTime) {
    const DirectX::XMFLOAT4 normal = {normalR, normalG, normalB, normalA};
    const DirectX::XMFLOAT4 selected = {selectedR, selectedG, selectedB, selectedA};
    const DirectX::XMFLOAT4 white = {1.0f, 1.0f, 1.0f, 1.0f};
    const DirectX::XMFLOAT4 navy = {0.03f, 0.06f, 0.16f, 1.0f};

    for (int i = 0; i < kButtonCount; ++i) {
        UIButton* b = m_buttons[i];
        if (!b)
            continue;
        b->SetVisible(visible);
        if (!visible)
            continue;
        const float delay = buttonStagger * static_cast<float>(i);
        const float p = title_screen::Progress(slideTime, delay, buttonSlideSeconds);
        const float offset = title_screen::SlideOffset(slideTime, delay, buttonSlideSeconds, buttonSlide);
        b->SetPosition({m_buttonPos[i].x - offset, m_buttonPos[i].y});

        bool lit = (i == m_selected);
        if (m_state == State::Confirm && i == m_confirmed)
            lit = title_screen::Flash(m_stateTime, 0.14f);
        const DirectX::XMFLOAT4 fill = WithAlpha(lit ? selected : normal, p);
        const DirectX::XMFLOAT4 text = WithAlpha(lit ? navy : white, p);
        b->SetColor(fill);
        b->SetHoverColor(fill);   // the script owns the selection look
        b->SetPressedColor(fill);
        b->SetTextColor(text);
        b->SetTextHoverColor(text);
    }

    if (m_chevron) {
        UIButton* b = (m_selected >= 0 && m_selected < kButtonCount) ? m_buttons[m_selected] : nullptr;
        m_chevron->SetVisible(visible && b);
        if (visible && b) {
            const float bob = 6.0f * std::sin(m_time * 6.0f);
            const DirectX::XMFLOAT2 pos = b->GetPosition();
            m_chevron->SetPosition({pos.x - m_chevron->GetWidth() - kChevronGap + bob,
                                    pos.y + (b->GetHeight() - m_chevron->GetHeight()) * 0.5f});
            DirectX::XMFLOAT4 c = m_chevron->GetColor();
            c.w = title_screen::Progress(slideTime, 0.0f, buttonSlideSeconds);
            m_chevron->SetColor(c);
        }
    }
}

void SampleTitleScreenScript::UpdateAttract() {
    LayoutButtons(false, 0.0f);
    SetHint(hintText, 0.0f);
    if (m_pressStart) {
        const float fadeIn = title_screen::Progress(m_time, introSeconds * 0.6f, introSeconds * 0.4f);
        m_pressStart->SetVisible(fadeIn > 0.0f);
        DirectX::XMFLOAT4 c = m_pressStart->GetColor();
        c.w = m_pressStartAlpha * fadeIn * title_screen::Blink(m_stateTime, blinkPeriod, 0.25f);
        m_pressStart->SetColor(c);
    }
    if (m_time >= introSeconds * 0.6f && (m_confirm || m_click))
        Enter(State::Menu);
}

void SampleTitleScreenScript::UpdateMenu() {
    if (m_pressStart)
        m_pressStart->SetVisible(false);

    // Mouse hover picks a button; a click on it confirms it.
    int hovered = -1;
    for (int i = 0; i < kButtonCount; ++i)
        if (m_buttons[i] && m_buttons[i]->IsHovered())
            hovered = i;
    if (hovered >= 0 && hovered != m_lastHovered) { // the mouse moved onto a button
        m_selected = hovered;
        m_idle = 0.0f;
    }
    m_lastHovered = hovered;
    if (m_move != 0) {
        m_selected = title_screen::Navigate(m_selected, m_move, kButtonCount);
        m_idle = 0.0f;
    }

    const bool ready = m_stateTime >= buttonSlideSeconds * 0.5f; // ignore the opening press
    if (ready && (m_confirm || (m_click && hovered >= 0))) {
        m_idle = 0.0f;
        Activate(m_click && hovered >= 0 ? hovered : m_selected);
        if (m_state != State::Menu)
            return;
    }
    if (m_back) {
        Enter(State::Attract);
        return;
    }

    if (m_messageTime >= 0.0f && m_messageTime < kMessageSeconds)
        SetHint(optionsMessage, 1.0f);
    else
        SetHint(hintText, title_screen::Progress(m_stateTime, buttonSlideSeconds, 0.3f));

    LayoutButtons(true, m_stateTime);
    if (idleSeconds > 0.0f && m_idle >= idleSeconds)
        Enter(State::Attract);
}

void SampleTitleScreenScript::UpdateConfirm() {
    SetHint(hintText, 0.0f);
    LayoutButtons(true, buttonSlideSeconds + buttonStagger * kButtonCount);
    if (m_kickoff) {
        const bool on = m_stateTime < confirmSeconds * 0.75f
            ? true : title_screen::Flash(m_stateTime, 0.12f);
        DirectX::XMFLOAT4 c = m_kickoff->GetColor();
        c.w = on ? 1.0f : 0.0f;
        m_kickoff->SetColor(c);
    }
    if (m_stateTime >= confirmSeconds)
        Enter(State::Attract);
}

void SampleTitleScreenScript::OnUpdate(engine::GameObject&, float) {
    // Real time: the director's slow motion must not slow the menu.
    const double now = ScriptApi_GetRealTimeSeconds();
    float dt = m_lastReal < 0.0 ? 0.0f : static_cast<float>(now - m_lastReal);
    m_lastReal = now;
    if (!(dt >= 0.0f) || dt > 0.1f)
        dt = 0.1f;

    if (m_state == State::Resolve) {
        if (!Resolve())
            return;
        Enter(State::Attract);
    }

    m_time += dt;
    m_stateTime += dt;
    m_idle += dt;
    if (m_messageTime >= 0.0f)
        m_messageTime += dt;

    PollInput();
    UpdateLogo();
    switch (m_state) {
    case State::Attract: UpdateAttract(); break;
    case State::Menu: UpdateMenu(); break;
    case State::Confirm: UpdateConfirm(); break;
    case State::Resolve: break;
    }
}

bool SampleTitleScreenScript::Update_IsParallelSafe() const {
    // Changes canvas elements.
    return false;
}
