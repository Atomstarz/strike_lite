#include "Engine/Input.h"
#include "raylib.h"
#include <string>

static bool codeDown(int code) {
    if (code >= kMouseBtnBase && code < kMouseBtnBase + 16) return IsMouseButtonDown(code - kMouseBtnBase);
    if (code == kWheelUp) return GetMouseWheelMove() > 0.f;
    if (code == kWheelDown) return GetMouseWheelMove() < 0.f;
    return IsKeyDown(code);
}
static bool codePressed(int code) {
    if (code >= kMouseBtnBase && code < kMouseBtnBase + 16) return IsMouseButtonPressed(code - kMouseBtnBase);
    if (code == kWheelUp) return GetMouseWheelMove() > 0.f;
    if (code == kWheelDown) return GetMouseWheelMove() < 0.f;
    return IsKeyPressed(code);
}

void Input::setBindings(const std::array<int, kActionCount>& k) {
    keys_ = k;
    wheelBound_ = false;
    for (int c : k) if (c == kWheelUp || c == kWheelDown) wheelBound_ = true;
}

void Input::setCaptured(bool c) {
    if (c == captured_) return;
    captured_ = c;
    if (c) { DisableCursor(); skip_ = 2; } else { EnableCursor(); }
}

void Input::update() {
    move_ = {0.f, 0.f};
    if (codeDown(keys_[ActForward])) move_.y += 1.f;
    if (codeDown(keys_[ActBack])) move_.y -= 1.f;
    if (codeDown(keys_[ActRight])) move_.x += 1.f;
    if (codeDown(keys_[ActLeft])) move_.x -= 1.f;

    if (captured_ && skip_ == 0) { Vector2 d = GetMouseDelta(); look_ = {d.x, d.y}; }
    else look_ = {0.f, 0.f};
    if (skip_ > 0) --skip_;

    jump_ = codeDown(keys_[ActJump]);
    jumpPressed_ = codePressed(keys_[ActJump]);
    if (toggleCrouch_) { if (codePressed(keys_[ActCrouch])) crouchLatch_ = !crouchLatch_; crouch_ = crouchLatch_; }
    else { crouch_ = codeDown(keys_[ActCrouch]); crouchLatch_ = false; }
    use_ = codeDown(keys_[ActUse]);
    buy_ = codePressed(keys_[ActBuy]);
    quiet_ = codeDown(keys_[ActQuiet]);
    fireHeld_ = captured_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    firePressed_ = captured_ && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    reload_ = codePressed(keys_[ActReload]);
    inspect_ = captured_ && codePressed(keys_[ActInspect]);
    slot_ = 0;
    for (int k = 0; k < 5; ++k) if (IsKeyPressed(KEY_ONE + k)) slot_ = k + 1;
    if (toggleAim_) { if (captured_ && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) aimLatch_ = !aimLatch_; aim_ = aimLatch_ && captured_; }
    else { aim_ = captured_ && IsMouseButtonDown(MOUSE_BUTTON_RIGHT); aimLatch_ = false; }
    next_ = IsKeyPressed(KEY_Q) || (captured_ && !wheelBound_ && GetMouseWheelMove() != 0.f);
    esc_ = IsKeyPressed(KEY_ESCAPE);
}

std::string Input::keyName(int k) {
    if (k == kWheelUp) return "Wheel Up";
    if (k == kWheelDown) return "Wheel Down";
    if (k >= kMouseBtnBase && k < kMouseBtnBase + 16) return "Mouse " + std::to_string(k - kMouseBtnBase + 1);
    if (k >= KEY_A && k <= KEY_Z) return std::string(1, (char)k);
    if (k >= KEY_ZERO && k <= KEY_NINE) return std::string(1, (char)k);
    if (k >= KEY_F1 && k <= KEY_F12) return "F" + std::to_string(k - KEY_F1 + 1);
    switch (k) {
    case KEY_SPACE: return "Space";
    case KEY_LEFT_SHIFT: return "L-Shift";   case KEY_RIGHT_SHIFT: return "R-Shift";
    case KEY_LEFT_CONTROL: return "L-Ctrl";  case KEY_RIGHT_CONTROL: return "R-Ctrl";
    case KEY_LEFT_ALT: return "L-Alt";       case KEY_RIGHT_ALT: return "R-Alt";
    case KEY_TAB: return "Tab";              case KEY_CAPS_LOCK: return "Caps Lock";
    case KEY_UP: return "Up";                case KEY_DOWN: return "Down";
    case KEY_LEFT: return "Left";            case KEY_RIGHT: return "Right";
    case KEY_ENTER: return "Enter";          case KEY_BACKSPACE: return "Backspace";
    default: return "Key " + std::to_string(k);
    }
}