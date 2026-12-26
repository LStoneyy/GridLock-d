#include "game/render/world.hpp"

#include "game/render/palette_raylib.hpp"

namespace gridlock::render {

namespace {

Texture2D makeTexture(const Raster& source) {
    Image image{};
    image.width = source.width();
    image.height = source.height();
    image.mipmaps = 1;
    image.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    // Rgba (see palette.hpp) is laid out exactly like this format, so pixels() can be handed
    // to raylib directly, here and in UpdateTexture below.
    image.data = const_cast<void*>(static_cast<const void*>(source.pixels().data()));
    Texture2D texture = LoadTextureFromImage(image);
    SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    return texture;
}

}  // namespace

WorldRenderer::WorldRenderer(const Level& level)
    : level_(level), baked_(bakeStaticWorld(level)), frame_(baked_.pixels), texture_(makeTexture(baked_.pixels)) {}

WorldRenderer::~WorldRenderer() {
    UnloadTexture(texture_);
}

void WorldRenderer::draw(double animTimeSeconds, const CarVisual& visual, const SparkSystem& sparks) {
    frame_ = baked_.pixels;
    drawFrame(frame_, baked_, level_, animTimeSeconds, visual, sparks);
    UpdateTexture(texture_, frame_.pixels().data());
    DrawTexture(texture_, 0, static_cast<int>(kPlayfieldOffsetY), WHITE);
}

}  // namespace gridlock::render
