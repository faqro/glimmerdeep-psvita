#pragma once
#include "assets_meta.hpp"
#include <cstdint>
#include <string>
#include <vector>

enum class BlendMode : uint8_t { Alpha = 0, Additive };
enum class TintMode : uint8_t { Multiply = 0, Fill };

// Software renderer: scenes draw in a 480x270 logical pixel space, the frame is rasterised into a 480x272 surface and
// doubled with nearest-neighbour into the Vita's 960x544 display framebuffer.
class Renderer {
public:
    void init();
    void shutdown();

    // High quality rasterises at the display's native 960x544, otherwise at 480x272 doubled on output
    void setHighQuality(bool high);
    bool highQuality() const { return ss_ == 2; }
    void acquireScreens();
    void releaseScreens();

    int viewWidth() const { return viewW_; }
    int viewHeight() const { return 270; }
    bool isWidescreen() const { return viewW_ == 480; }
    float menuOffsetX() const { return static_cast<float>(viewW_ - 360) * 0.5f; }

    // beginFrame clears the frame; endFrame rasterises, presents and waits for the vertical blank.
    void beginFrame(uint32_t clearColor = 0x0b0917);
    void endFrame();

    // Switch between screen space and world space (camera centered at camX, camY with zoom)
    void setScreenSpace();
    void setWorldSpace(float camX, float camY, float zoom);

    // Primitives
    void fillRect(float x, float y, float w, float h, uint32_t rgb, float alpha = 1.0f);
    void strokeRect(float x, float y, float w, float h, float thickness, uint32_t rgb, float alpha = 1.0f);
    void fillCircle(float cx, float cy, float radius, uint32_t rgb, float alpha = 1.0f, int segments = 20, BlendMode blend = BlendMode::Alpha);
    void strokeCircle(float cx, float cy, float radius, float thickness, uint32_t rgb, float alpha = 1.0f, int segments = 24);
    void fillEllipse(float cx, float cy, float rx, float ry, uint32_t rgb, float alpha = 1.0f, int segments = 20);
    void strokeEllipse(float cx, float cy, float rx, float ry, float thickness, uint32_t rgb, float alpha = 1.0f, int segments = 20);
    void drawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t rgb, float alpha = 1.0f);
    void fillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t rgb, float alpha = 1.0f);
    void drawArc(float cx, float cy, float radius, float startAng, float endAng, float thickness, uint32_t rgb, float alpha = 1.0f, int segments = 16);

    // Sprites & Splash
    void drawSplash(float x, float y, float w, float h, float alpha = 1.0f);

    void drawSprite(
        Assets::TexId id,
        float x,
        float y,
        int frame = 0,
        float scaleX = 1.0f,
        float scaleY = 1.0f,
        float rotationRad = 0.0f,
        uint32_t tintRgb = 0xffffff,
        float alpha = 1.0f,
        bool flipX = false,
        float originX = 0.5f,
        float originY = 0.5f,
        BlendMode blend = BlendMode::Alpha,
        TintMode tintMode = TintMode::Multiply,
        float cropTopFrac = 1.0f // draw only the top fraction of the frame (0..1)
    );

    void drawSpriteSized(
        Assets::TexId id,
        float x,
        float y,
        float w,
        float h,
        int frame = 0,
        uint32_t tintRgb = 0xffffff,
        float alpha = 1.0f,
        float originX = 0.5f,
        float originY = 0.5f
    );

    void drawSpriteKey(
        const char* key,
        float x,
        float y,
        int frame = 0,
        float scaleX = 1.0f,
        float scaleY = 1.0f,
        float rotationRad = 0.0f,
        uint32_t tintRgb = 0xffffff,
        float alpha = 1.0f,
        bool flipX = false,
        float originX = 0.5f,
        float originY = 0.5f,
        BlendMode blend = BlendMode::Alpha,
        TintMode tintMode = TintMode::Multiply,
        float cropTopFrac = 1.0f
    );

    // Pixel Font (matches Phaser PixelFont.ts)
    void drawText(
        float x,
        float y,
        const std::string& text,
        float size = 8.0f,
        uint32_t color = 0xffffff,
        float originX = 0.0f,
        float originY = 0.0f,
        float maxWidth = 0.0f,
        float alpha = 1.0f
    );

    void drawOutlinedText(
        float x,
        float y,
        const std::string& text,
        float size = 8.0f,
        uint32_t color = 0xffffff,
        uint32_t borderColor = 0x000000,
        float originX = 0.0f,
        float originY = 0.0f,
        float maxWidth = 0.0f,
        float alpha = 1.0f
    );

    void measureText(const std::string& text, float size, float maxWidth, float& outW, float& outH) const;

private:
    void drawTextLines(float x, float y, const std::vector<std::string>& lines, float size, uint32_t color,
                       float originX, float originY, float alpha);

    struct Surface {
        uint32_t* px = nullptr;
        int w = 0;
        int h = 0;
    };
    struct Texture {
        const uint32_t* px = nullptr;
        int w = 0;
        int h = 0;
    };


    void solidTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t rgb, float alpha);
    void solidQuad(const float* xs, const float* ys, uint32_t rgb, float alpha);
    // Draws the parallelogram p0 (top-left), p1 (top-right), p3 (bottom-left) sampling texels [tu0,tu1] x [tv0,tv1] (texel units, tu0 > tu1 flips)
    void texturedQuad(const Texture& tex, float p0x, float p0y, float p1x, float p1y, float p3x, float p3y,
                      float tu0, float tv0, float tu1, float tv1, float clampU0, float clampU1, float clampV0, float clampV1,
                      uint32_t tintRgb, float alpha, BlendMode blend, TintMode tintMode, bool opaqueTex = false);
    void xf(float x, float y, float& ox, float& oy) const {
        ox = x * xfScale_ + xfX_;
        oy = y * xfScale_ + xfY_;
    }

    int viewW_ = 480;
    bool hasForeground_ = false;
    BlendMode shapeBlend_ = BlendMode::Alpha;
    Surface tv_;
    Surface* cur_ = nullptr;
    float xfScale_ = 1.0f;
    float xfX_ = 0.0f;
    float xfY_ = 0.0f;

    uint32_t* atlas_ = nullptr;
    std::vector<uint8_t> opaque_;
    int maxFrames_ = 1;
    uint32_t* splash_ = nullptr;
    Texture atlasTex_;
    Texture splashTex_;

    int32_t fbBlock_[2] = { -1, -1 };
    void* fb_[2] = { nullptr, nullptr };
    int fbBack_ = 0;
    int ss_ = 2;
    int slowFrames_ = 0;
    int qualityFrames_ = 0;
    uint64_t frameStartUs_ = 0;
};

extern Renderer g_gfx;
