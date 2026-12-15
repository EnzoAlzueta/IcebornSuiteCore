#pragma once
#include "../sdk/1.0.0-dev.1/iceborn_panel.h"
#include "../sdk/timer-dev.1/iceborn_timer.h"
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <span>
#include "settings.hpp"
#include "runtime.hpp"
#include "crowns.hpp"

class PanelPainter {
    Microsoft::WRL::ComPtr<IDWriteFactory> factory_;
    void fittedText(ID2D1RenderTarget*, const wchar_t*, IDWriteTextFormat*, D2D1_RECT_F) const;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> title_, detail_, heading_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> healthTitle_, healthValues_, clock_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
public:
    static constexpr float healthWidth=384.f, healthHeight=36.f, healthStep=44.f;
    struct PanelDimensions { float width,height,step; };
    static constexpr PanelDimensions healthDimensions(meter::HealthStyle style) {
        if(style==meter::HealthStyle::Compact)return {190.f,23.f,28.f};
        if(style==meter::HealthStyle::Numbers)return {108.f,19.f,22.f};
        return {healthWidth,healthHeight,healthStep};
    }
    static constexpr float timerWidth=255.f,timerHeight=29.f,timerStep=34.f;
    static constexpr PanelDimensions timerDimensions(bool compact) {
        return compact?PanelDimensions{166.f,21.f,25.f}:PanelDimensions{timerWidth,timerHeight,timerStep};
    }
    static constexpr float crownWidth=250.f,crownHeight=30.f,crownStep=34.f;
    static constexpr float clockWidth=96.f,clockHeight=30.f;
    HRESULT initialize(ID2D1RenderTarget* target);
    void drawMenu(ID2D1RenderTarget*,const meter::Menu&,float w,float h,bool realHealth) const;
    // Caller owns BeginDraw/EndDraw so all modules share a pass.
    void draw(ID2D1RenderTarget* target, std::span<const IcebornRow> rows,
              float left, float top, float scale,float opacity,float backgroundOpacity,
              meter::HealthStyle style=meter::HealthStyle::Full) const;
    void drawTimers(ID2D1RenderTarget*,std::span<const IcebornTimerRow>,float left,float top,float scale,
                    std::span<const uint8_t> progress={}) const;
    void drawCrowns(ID2D1RenderTarget*,std::span<const meter::CrownNotice>,float left,float top,
                    float scale,float opacity,float backgroundOpacity) const;
    void drawClock(ID2D1RenderTarget*,const wchar_t* text,float left,float top,float scale,
                   float opacity,float backgroundOpacity,bool accent=true) const;
    void drawBuffBars(ID2D1RenderTarget*,std::span<const IcebornHudBar>) const;
};
