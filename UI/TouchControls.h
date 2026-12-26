// On-screen touch controls (Android / touchscreens). Fingers are translated into the same gamepad
// inputs the rest of the game already understands, so every system works unchanged with touch.
#pragma once
#include "UI2D.h"
#include "../Platform/Platform.h"
#include <string>
#include <vector>

namespace tw {

class TouchControls {
public:
    bool enabled = false;
    // Menu taps for the frame (normalized coordinates), consumed by the menu code.
    bool tapped = false;
    float tapX = 0, tapY = 0;

    struct Button { const char* label; float x, y, r; int pad; bool trigger; };  // trigger: 0 = RT, 1 = LT

    std::vector<Button> layout(bool inVehicle, bool heli) const {
        std::vector<Button> b;
        if (inVehicle) {
            b.push_back({"GAS", 0.91f, 0.72f, 0.10f, -1, true});
            b.push_back({"BRAKE", 0.77f, 0.82f, 0.08f, -2, true});
            b.push_back({heli ? "UP" : "DRIFT", 0.91f, 0.44f, 0.07f, (int)PadButton::A, false});
            if (heli) b.push_back({"DOWN", 0.79f, 0.56f, 0.07f, (int)PadButton::B, false});
            b.push_back({"EXIT", 0.66f, 0.62f, 0.065f, (int)PadButton::Y, false});
            b.push_back({"HORN", 0.64f, 0.85f, 0.06f, (int)PadButton::LStick, false});
            b.push_back({"RADIO", 0.76f, 0.07f, 0.045f, (int)PadButton::DRight, false});
        } else {
            b.push_back({"JUMP", 0.91f, 0.80f, 0.085f, (int)PadButton::A, false});
            b.push_back({"FIRE", 0.80f, 0.62f, 0.08f, -1, true});
            b.push_back({"AIM", 0.79f, 0.86f, 0.07f, -2, true});
            b.push_back({"ENTER", 0.92f, 0.55f, 0.065f, (int)PadButton::Y, false});
            b.push_back({"ACT", 0.68f, 0.80f, 0.065f, (int)PadButton::X, false});
        }
        b.push_back({"II", 0.97f, 0.07f, 0.045f, (int)PadButton::Start, false});
        b.push_back({"MAP", 0.90f, 0.07f, 0.045f, (int)PadButton::Back, false});
        b.push_back({"CAM", 0.83f, 0.07f, 0.045f, (int)PadButton::RStick, false});
        b.push_back({"CINE", 0.69f, 0.07f, 0.045f, (int)PadButton::DUp, false});
        return b;
    }

    // Translate touches into pad state. aspect = width / height.
    void apply(InputState& in, bool playing, bool inVehicle, bool heli, float aspect, float pxW, float pxH) {
        tapped = false;
        if (!enabled) return;
        for (TouchPoint& t : in.touches)
            if (t.began) { tapped = true; tapX = t.x; tapY = t.y; }
        if (!playing) { stickId_ = lookId_ = -1; return; }
        auto buttons = layout(inVehicle, heli);
        in.padConnected = true;
        float lx = 0, ly = 0;
        for (TouchPoint& t : in.touches) {
            if (!t.active) continue;
            // Which button (if any) is under this finger?
            int hit = -1;
            for (size_t i = 0; i < buttons.size(); i++) {
                float dx = (t.x - buttons[i].x) * aspect, dy = t.y - buttons[i].y;
                if (dx * dx + dy * dy < buttons[i].r * buttons[i].r * 1.3f) hit = (int)i;
            }
            if (t.began && hit < 0 && t.x < 0.45f && t.y > 0.3f && stickId_ < 0) { stickId_ = t.id; stickX_ = t.x; stickY_ = t.y; }
            if (t.began && hit < 0 && t.x >= 0.45f && lookId_ < 0) lookId_ = t.id;
            if (t.id == stickId_) {
                float r = 0.13f;
                lx = clampf((t.x - stickX_) * aspect / r, -1.f, 1.f);
                ly = clampf((t.y - stickY_) / r, -1.f, 1.f);
                knobX_ = stickX_ + lx * r / aspect; knobY_ = stickY_ + ly * r;
                if (t.ended) stickId_ = -1;
                continue;
            }
            if (t.id == lookId_) {
                in.mouseDX += t.dx * pxW * 0.9f;
                in.mouseDY += t.dy * pxH * 0.9f;
                if (t.ended) lookId_ = -1;
                continue;
            }
            if (hit >= 0) {
                const Button& b = buttons[hit];
                if (b.pad == -1) in.padRT = 1.f;
                else if (b.pad == -2) in.padLT = 1.f;
                else {
                    if (!t.ended) in.padDown[b.pad] = true;
                    if (t.began) in.padPressed[b.pad] = true;
                }
                held_.push_back(hit);
            }
        }
        in.padLX = lx; in.padLY = ly;
        if (stickId_ < 0) { knobX_ = stickX_; knobY_ = stickY_; }
        lastButtons_ = buttons;
        heldDraw_ = held_;
        held_.clear();
    }

    // Release digital buttons whose fingers lifted (called before apply each frame).
    void releaseAll(InputState& in) {
        if (!enabled) return;
        for (bool& d : in.padDown) d = false;
        in.padRT = in.padLT = 0;
    }

    void draw(UI2D& ui, float W, float H, float s) const {
        if (!enabled) return;
        // Joystick (floating: drawn where the thumb went down, or a hint position).
        float bx = stickId_ >= 0 ? stickX_ : 0.16f, by = stickId_ >= 0 ? stickY_ : 0.74f;
        float kx = stickId_ >= 0 ? knobX_ : bx, ky = stickId_ >= 0 ? knobY_ : by;
        ui.disc(bx * W, by * H, 0.13f * H, Vec4(1, 1, 1, 0.10f), 28);
        ui.ring(bx * W, by * H, 0.13f * H, 2 * s, Vec4(1, 1, 1, 0.35f), 28);
        ui.disc(kx * W, ky * H, 0.055f * H, Vec4(1, 1, 1, 0.35f), 20);
        for (size_t i = 0; i < lastButtons_.size(); i++) {
            const Button& b = lastButtons_[i];
            bool held = false;
            for (int h : heldDraw_) held |= h == (int)i;
            float cx = b.x * W, cy = b.y * H, r = b.r * H;
            ui.disc(cx, cy, r, held ? Vec4(1, 0.4f, 0.75f, 0.45f) : Vec4(0.05f, 0.02f, 0.12f, 0.35f), 24);
            ui.ring(cx, cy, r, 2 * s, Vec4(1, 1, 1, 0.5f), 24);
            float ts = r > 0.07f * H ? s * 1.6f : s * 1.2f;
            ui.text(cx, cy - 3.5f * ts, b.label, ts, Vec4(1, 1, 1, 0.9f), 1, false);
        }
    }

private:
    long long stickId_ = -1, lookId_ = -1;
    float stickX_ = 0.16f, stickY_ = 0.74f, knobX_ = 0.16f, knobY_ = 0.74f;
    std::vector<Button> lastButtons_;
    std::vector<int> held_, heldDraw_;
};

}  // namespace tw
