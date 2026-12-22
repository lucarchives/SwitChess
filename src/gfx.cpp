#include "gfx.hpp"
#include "lang.hpp"

#include <utility>
#include <tuple>
#include <fstream>
#include <SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

#ifdef CHESS_NX_SWITCH
#include <switch.h>
#endif

namespace {

constexpr int DiscSize = 128;
constexpr int BlurSize = 96;
constexpr int BlurMargin = 24;

SDL_Texture* alphaTexture(SDL_Renderer* renderer, int size, float (*alpha)(float, float)) {
    std::vector<Uint32> pixels(static_cast<std::size_t>(size) * size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float value = std::clamp(alpha(x + 0.5F, y + 0.5F), 0.0F, 1.0F);
            pixels[static_cast<std::size_t>(y) * size + x] =
                0x00FFFFFFU | (static_cast<Uint32>(value * 255.0F) << 24);
        }
    }
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_STATIC, size, size);
    if (texture == nullptr) return nullptr;
    SDL_UpdateTexture(texture, nullptr, pixels.data(), size * 4);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    return texture;
}

float discAlpha(float x, float y) {
    const float r = DiscSize / 2.0F;
    return r - std::hypot(x - r, y - r);
}

float blurAlpha(float x, float y) {
    const float low = BlurMargin + 8.0F, high = BlurSize - BlurMargin - 8.0F;
    const float dx = std::max({low - x, x - high, 0.0F});
    const float dy = std::max({low - y, y - high, 0.0F});
    const float t = std::clamp(1.0F - std::hypot(dx, dy) / (BlurMargin + 8.0F), 0.0F, 1.0F);
    return 0.42F * t * t;
}

const char* pieceFiles[2][6] = {
    {"wp.png", "wn.png", "wb.png", "wr.png", "wq.png", "wk.png"},
    {"bp.png", "bn.png", "bb.png", "br.png", "bq.png", "bk.png"}};

void tint(SDL_Texture* texture, SDL_Color color) {
    SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(texture, color.a);
}

// Réduction par moyenne de blocs : évite le crénelage des images de 300 px.
SDL_Surface* halve(SDL_Surface* source) {
    SDL_Surface* target = SDL_CreateRGBSurfaceWithFormat(
        0, source->w / 2, source->h / 2, 32, SDL_PIXELFORMAT_ARGB8888);
    if (target == nullptr) return nullptr;
    for (int y = 0; y < target->h; ++y) {
        auto* output = reinterpret_cast<Uint32*>(static_cast<Uint8*>(target->pixels) + y * target->pitch);
        for (int x = 0; x < target->w; ++x) {
            unsigned a = 0, r = 0, g = 0, b = 0;
            for (int dy = 0; dy < 2; ++dy) {
                const auto* input = reinterpret_cast<const Uint32*>(
                    static_cast<const Uint8*>(source->pixels) + (2 * y + dy) * source->pitch);
                for (int dx = 0; dx < 2; ++dx) {
                    const Uint32 pixel = input[2 * x + dx];
                    const unsigned alpha = pixel >> 24;
                    a += alpha;
                    r += ((pixel >> 16) & 255) * alpha;
                    g += ((pixel >> 8) & 255) * alpha;
                    b += (pixel & 255) * alpha;
                }
            }
            output[x] = a == 0 ? 0 : ((a / 4) << 24) | ((r / a) << 16) | ((g / a) << 8) | (b / a);
        }
    }
    return target;
}

}  // namespace

bool Gfx::initialize(const std::string& assetDirectory, bool hidden, std::string& error) {
    assets_ = assetDirectory;
    const auto fail = [&](const char* reason) {
        error = reason;
        shutdown();
        return false;
    };
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) return fail(SDL_GetError());
    if (TTF_Init() != 0) return fail(TTF_GetError());
    if ((IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG) == 0) return fail(IMG_GetError());
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
#ifdef CHESS_NX_SWITCH
    const Uint32 flags = SDL_WINDOW_FULLSCREEN_DESKTOP;
#else
    const Uint32 flags = hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE;
#endif
    window_ = SDL_CreateWindow("SwitChess", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               ScreenWidth, ScreenHeight, flags);
    if (window_ == nullptr) return fail(SDL_GetError());
    if (!hidden) {
        renderer_ = SDL_CreateRenderer(window_, -1,
                                       SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    }
    if (renderer_ == nullptr) renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    if (renderer_ == nullptr) return fail(SDL_GetError());
    SDL_RenderSetLogicalSize(renderer_, ScreenWidth, ScreenHeight);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    disc_ = alphaTexture(renderer_, DiscSize, discAlpha);
    blur_ = alphaTexture(renderer_, BlurSize, blurAlpha);
    if (disc_ == nullptr || blur_ == nullptr) return fail(SDL_GetError());
    updateScale();
    findSystemFonts();
    if (font(20, false) == nullptr || font(20, true) == nullptr) return fail(TTF_GetError());
    for (int color = 0; color < 2; ++color) {
        for (int i = 0; i < 6; ++i) {
            pieces_[color][i] = loadImage(assets_ + "/images/pieces/classique/" + pieceFiles[color][i], 150, error);
            if (pieces_[color][i] == nullptr) {
                shutdown();
                return false;
            }
        }
    }
    return true;
}

void Gfx::shutdown() {
    clearLabels();
    clearFonts();
    for (auto& side : pieces_) {
        for (SDL_Texture*& texture : side) {
            if (texture != nullptr) SDL_DestroyTexture(texture);
            texture = nullptr;
        }
    }
    for (auto& [key, texture] : images_) {
        if (texture != nullptr) SDL_DestroyTexture(texture);
    }
    images_.clear();
    for (SDL_Texture** texture : {&disc_, &blur_, &board_}) {
        if (*texture != nullptr) SDL_DestroyTexture(*texture);
        *texture = nullptr;
    }
    if (renderer_ != nullptr) SDL_DestroyRenderer(renderer_);
    if (window_ != nullptr) SDL_DestroyWindow(window_);
    renderer_ = nullptr;
    window_ = nullptr;
    if (TTF_WasInit()) TTF_Quit();
#ifdef CHESS_NX_SWITCH
    if (!systemFonts_.empty()) plExit();
    systemFonts_.clear();
#endif
    IMG_Quit();
}

SDL_Texture* Gfx::loadImage(const std::string& path, int size, std::string& error) {
    SDL_Surface* loaded = IMG_Load(path.c_str());
    if (loaded == nullptr) {
        error = say("Image illisible : {0}", {path});
        return nullptr;
    }
    SDL_Surface* surface = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(loaded);
    while (surface != nullptr && surface->w >= size * 2) {
        SDL_Surface* smaller = halve(surface);
        SDL_FreeSurface(surface);
        surface = smaller;
    }
    if (surface == nullptr) {
        error = SDL_GetError();
        return nullptr;
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_FreeSurface(surface);
    if (texture == nullptr) error = SDL_GetError();
    else SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    return texture;
}

bool Gfx::applySkin(const TexturePackManager& packs, const BoardStyle& board,
                    const std::string& pieces, std::string& error) {
    if (board_ != nullptr) SDL_DestroyTexture(board_);
    board_ = nullptr;
    style_ = &board;
    const std::string custom = packs.activeAssetPath("board.png");
    if (!custom.empty()) board_ = loadImage(custom, 800, error);
    else if (board.textured) board_ = loadImage(assets_ + "/images/boards/" + board.key + ".png", 800, error);
    for (int color = 0; color < 2; ++color) {
        for (int i = 0; i < 6; ++i) {
            const std::string file = packs.activeAssetPath(std::string("Pieces/") + pieceFiles[color][i]);
            SDL_Texture* texture = file.empty() ? nullptr : loadImage(file, 150, error);
            if (texture == nullptr) {
                texture = loadImage(assets_ + "/images/pieces/" + pieces + "/" + pieceFiles[color][i], 150, error);
            }
            if (texture == nullptr) continue;  // on garde l'ancienne image
            SDL_DestroyTexture(pieces_[color][i]);
            pieces_[color][i] = texture;
        }
    }
    return error.empty();
}

void Gfx::image(const std::string& name, const SDL_Rect& rect, Uint8 alpha) {
    auto found = images_.find(name);
    if (found == images_.end()) {
        std::string error;  // image absente : rien n'est dessiné
        found = images_.emplace(name, loadImage(assets_ + "/images/" + name + ".png", 256, error)).first;
    }
    if (found->second == nullptr) return;
    SDL_SetTextureAlphaMod(found->second, alpha);
    SDL_RenderCopy(renderer_, found->second, nullptr, &rect);
}

// Coins découpés dans l'image elle-même : ils restent justes sur n'importe quel fond.
SDL_Texture* Gfx::loadRounded(const std::string& path, float radius, std::string& error) {
    SDL_Surface* loaded = IMG_Load(path.c_str());
    SDL_Surface* surface = loaded == nullptr ? nullptr : SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(loaded);
    if (surface == nullptr) {
        error = say("Image illisible : {0}", {path});
        return nullptr;
    }
    const float size = static_cast<float>(surface->w), r = radius * size;
    for (int y = 0; y < surface->h; ++y) {
        auto* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(surface->pixels) + y * surface->pitch);
        for (int x = 0; x < surface->w; ++x) {
            const float dx = std::max({r - x - 0.5F, x + 0.5F - (size - r), 0.0F});
            const float dy = std::max({r - y - 0.5F, y + 0.5F - (size - r), 0.0F});
            const float alpha = std::clamp(r - std::hypot(dx, dy) + 0.5F, 0.0F, 1.0F);
            row[x] = (row[x] & 0x00FFFFFFU) | (static_cast<Uint32>((row[x] >> 24) * alpha) << 24);
        }
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_FreeSurface(surface);
    if (texture == nullptr) error = SDL_GetError();
    else SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    return texture;
}

void Gfx::portrait(const std::string& name, const SDL_Rect& rect, int radius) {
    const std::string key = "#" + std::to_string(radius * 100 / std::max(1, rect.w)) + name;
    auto found = images_.find(key);
    if (found == images_.end()) {
        std::string error;
        found = images_.emplace(key, loadRounded(assets_ + "/images/bots/" + name.substr(0, name.find('@')) + ".png",
                                                 static_cast<float>(radius) / rect.w, error)).first;
    }
    if (found->second != nullptr) SDL_RenderCopy(renderer_, found->second, nullptr, &rect);
}

void Gfx::line(float x0, float y0, float x1, float y1, float thickness, SDL_Color color) {
    const float length = std::hypot(x1 - x0, y1 - y0);
    if (length < 0.01F) return;
    const float nx = -(y1 - y0) / length * thickness / 2, ny = (x1 - x0) / length * thickness / 2;
    const SDL_Vertex vertices[4] = {{{x0 + nx, y0 + ny}, color, {0, 0}}, {{x1 + nx, y1 + ny}, color, {0, 0}},
                                    {{x1 - nx, y1 - ny}, color, {0, 0}}, {{x0 - nx, y0 - ny}, color, {0, 0}}};
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_, nullptr, vertices, 4, indices, 6);
}

void Gfx::arrow(float x0, float y0, float x1, float y1, float thickness, SDL_Color color) {
    const float length = std::hypot(x1 - x0, y1 - y0);
    if (length < 0.01F) return;
    const float ux = (x1 - x0) / length, uy = (y1 - y0) / length, head = thickness * 2.1F;
    const float bx = x1 - ux * head, by = y1 - uy * head;
    line(x0 + ux * thickness, y0 + uy * thickness, bx, by, thickness, color);
    const float w = thickness * 1.5F;
    const SDL_Vertex vertices[3] = {{{x1, y1}, color, {0, 0}}, {{bx - uy * w, by + ux * w}, color, {0, 0}},
                                    {{bx + uy * w, by - ux * w}, color, {0, 0}}};
    SDL_RenderGeometry(renderer_, nullptr, vertices, 3, nullptr, 0);
}

void Gfx::updateScale() {
    int width = ScreenWidth, height = ScreenHeight;
    SDL_GetRendererOutputSize(renderer_, &width, &height);
    const float scale = std::clamp(
        std::min(width / static_cast<float>(ScreenWidth), height / static_cast<float>(ScreenHeight)),
        0.5F, 3.0F);
    if (std::fabs(scale - scale_) < 0.01F) return;
    // Mode portable <-> dock : les polices sont régénérées à la bonne définition.
    scale_ = scale;
    clearLabels();
    clearFonts();
}

void Gfx::clearLabels() {
    for (auto& [key, value] : labels_) {
        if (value.texture != nullptr) SDL_DestroyTexture(value.texture);
    }
    labels_.clear();
}

void Gfx::begin() {
    updateScale();
    const SDL_Color a = theme_->top, b = theme_->bottom;
    SDL_SetRenderDrawColor(renderer_, b.r, b.g, b.b, 255);
    SDL_RenderClear(renderer_);
    const float w = ScreenWidth, h = ScreenHeight;
    const SDL_Vertex vertices[4] = {
        {{0, 0}, a, {0, 0}}, {{w, 0}, a, {0, 0}}, {{w, h}, b, {0, 0}}, {{0, h}, b, {0, 0}}};
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_, nullptr, vertices, 4, indices, 6);
    if (a.r + a.g + a.b == 0) return;  // thème OLED : le noir reste noir
    // Halo de la couleur du thème dans un angle : donne de la profondeur au fond uni.
    constexpr int Rim = 40;
    SDL_Vertex halo[Rim + 1];
    int fan[Rim * 3];
    const float cx = w - 120, cy = 20, radius = 720;
    halo[0] = {{cx, cy}, withAlpha(theme_->accent, 34), {0, 0}};
    for (int i = 0; i < Rim; ++i) {
        const float a = 6.2831853F * i / Rim;
        halo[i + 1] = {{cx + radius * std::cos(a), cy + radius * std::sin(a)}, withAlpha(theme_->accent, 0), {0, 0}};
        fan[i * 3] = 0;
        fan[i * 3 + 1] = i + 1;
        fan[i * 3 + 2] = (i + 1) % Rim + 1;
    }
    SDL_RenderGeometry(renderer_, nullptr, halo, Rim + 1, fan, Rim * 3);
}

void Gfx::present() {
    SDL_RenderPresent(renderer_);
    if (labels_.size() < 500) return;
    const Uint32 now = SDL_GetTicks();
    for (auto it = labels_.begin(); it != labels_.end();) {
        if (now - it->second.lastUsed > 2000) {
            if (it->second.texture != nullptr) SDL_DestroyTexture(it->second.texture);
            it = labels_.erase(it);
        } else {
            ++it;
        }
    }
}

bool Gfx::screenshot(const std::string& path) {
    int width = 0, height = 0;
    SDL_GetRendererOutputSize(renderer_, &width, &height);
    SDL_Surface* surface =
        SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
    if (surface == nullptr) return false;
    const bool ok = SDL_RenderReadPixels(renderer_, nullptr, SDL_PIXELFORMAT_ARGB8888,
                                         surface->pixels, surface->pitch) == 0 &&
                    IMG_SavePNG(surface, path.c_str()) == 0;
    SDL_FreeSurface(surface);
    return ok;
}

void Gfx::fill(const SDL_Rect& rect, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer_, &rect);
}

void Gfx::round(const SDL_Rect& rect, int radius, SDL_Color color) {
    if (audit != nullptr) audit->push_back({rect, {}});
    const int r = std::min({radius, rect.w / 2, rect.h / 2});
    if (r <= 0) return fill(rect, color);
    fill({rect.x + r, rect.y, rect.w - 2 * r, rect.h}, color);
    fill({rect.x, rect.y + r, r, rect.h - 2 * r}, color);
    fill({rect.x + rect.w - r, rect.y + r, r, rect.h - 2 * r}, color);
    tint(disc_, color);
    const int half = DiscSize / 2;
    for (int corner = 0; corner < 4; ++corner) {
        const bool right = (corner & 1) != 0, low = (corner & 2) != 0;
        const SDL_Rect source{right ? half : 0, low ? half : 0, half, half};
        const SDL_Rect target{right ? rect.x + rect.w - r : rect.x,
                              low ? rect.y + rect.h - r : rect.y, r, r};
        SDL_RenderCopy(renderer_, disc_, &source, &target);
    }
}

void Gfx::ring(const SDL_Rect& rect, int radius, int thickness, SDL_Color outer, SDL_Color inner) {
    round(rect, radius, outer);
    round({rect.x + thickness, rect.y + thickness, rect.w - 2 * thickness, rect.h - 2 * thickness},
          radius - thickness, inner);
}

void Gfx::circle(int x, int y, int radius, SDL_Color color) {
    tint(disc_, color);
    const SDL_Rect target{x - radius, y - radius, 2 * radius, 2 * radius};
    SDL_RenderCopy(renderer_, disc_, nullptr, &target);
}

void Gfx::shadow(const SDL_Rect& rect) {
    const bool light = theme_->card.r > 128;  // sur fond clair, une ombre noire serait trop dure
    tint(blur_, light ? SDL_Color{40, 62, 96, 70} : SDL_Color{0, 0, 0, 255});
    const int m = BlurMargin, middle = BlurSize / 2;
    const int xs[4] = {rect.x - m, rect.x + middle - m, rect.x + rect.w - middle + m, rect.x + rect.w + m};
    const int ys[4] = {rect.y - m + 6, rect.y + middle - m + 6, rect.y + rect.h - middle + m + 6,
                       rect.y + rect.h + m + 6};
    if (xs[2] < xs[1] || ys[2] < ys[1]) return;
    const int s[4] = {0, middle, middle, BlurSize};
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) {
            const SDL_Rect source{i == 1 ? middle - 1 : s[i], j == 1 ? middle - 1 : s[j],
                                  i == 1 ? 1 : middle, j == 1 ? 1 : middle};
            const SDL_Rect target{xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]};
            SDL_RenderCopy(renderer_, blur_, &source, &target);
        }
    }
}

void Gfx::clip(const SDL_Rect* rect) { SDL_RenderSetClipRect(renderer_, rect); }

// Polices de la console pour le russe, le japonais, le chinois et le coréen.
void Gfx::findSystemFonts() {
#ifdef CHESS_NX_SWITCH
    if (R_FAILED(plInitialize(PlServiceType_User))) return;
    for (const PlSharedFontType type : {PlSharedFontType_Standard, PlSharedFontType_ChineseSimplified, PlSharedFontType_ExtChineseSimplified,
                                        PlSharedFontType_ChineseTraditional, PlSharedFontType_KO}) {
        PlFontData found{};
        if (R_SUCCEEDED(plGetSharedFontByType(&found, type))) systemFonts_.push_back({found.address, found.size, {}, static_cast<int>(type)});
    }
#else
    const char* chosen = SDL_getenv("SWITCHESS_POLICE");
    for (const char* path : {chosen != nullptr ? chosen : "", "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
                             "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"}) {
        if (std::ifstream(path).good()) systemFonts_.push_back({nullptr, 0, path, 0});
    }
#endif
}

// Un même caractère chinois se dessine autrement selon la langue : celle choisie passe en premier.
void Gfx::languageChanged() {
#ifdef CHESS_NX_SWITCH
    const std::string code = language().code;
    const int first = code == "zh-Hans" ? PlSharedFontType_ChineseSimplified : code == "zh-Hant" ? PlSharedFontType_ChineseTraditional
        : code == "ko" ? PlSharedFontType_KO : PlSharedFontType_Standard;
    std::stable_sort(systemFonts_.begin(), systemFonts_.end(), [first](const Source& a, const Source& b) {
        return std::pair(a.kind != first, a.kind) < std::pair(b.kind != first, b.kind);
    });
#endif
    clearLabels();
    clearFonts();
}

void Gfx::clearFonts() {
    for (auto& [key, value] : fonts_) if (value != nullptr) TTF_CloseFont(value);
    fonts_.clear();
    widths_.clear();
}

TTF_Font* Gfx::font(int size, bool bold, int source) {
    const auto [place, added] = fonts_.try_emplace({size, bold, source}, nullptr);
    if (!added) return place->second;
    const int pixels = std::max(6, static_cast<int>(std::lround(size * scale_ * (source == 0 ? 1.0F : 0.9F))));
    if (source > 0) {
        const Source& system = systemFonts_[source - 1];
        place->second = system.data == nullptr ? TTF_OpenFont(system.path.c_str(), pixels)
            : TTF_OpenFontRW(SDL_RWFromConstMem(system.data, static_cast<int>(system.size)), 1, pixels);
        // Le gras simulé épaissit les lettres sans les écarter : illisible en cyrillique.
        if (place->second != nullptr && bold && std::strcmp(language().code, "ru") != 0) TTF_SetFontStyle(place->second, TTF_STYLE_BOLD);
        return place->second;
    }
    // Titres en Outfit, textes courants en Barlow. Outfit est une police variable : les bits 16 et
    // suivants de l'indice désignent une graisse, la sixième étant SemiBold.
    const bool title = bold && size >= 20;
    const std::string path = assets_ + (title ? "/fonts/Outfit.ttf" : bold ? "/fonts/Barlow-SemiBold.ttf" : "/fonts/Barlow-Medium.ttf");
    place->second = TTF_OpenFontIndex(path.c_str(), pixels, title ? 6L << 16 : 0);
    return place->second;
}

namespace {

std::vector<std::pair<std::string, Uint32>> characters(const std::string& text) {
    std::vector<std::pair<std::string, Uint32>> result;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char lead = text[i];
        const std::size_t length = std::min<std::size_t>(lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4, text.size() - i);
        Uint32 code = length == 1 ? lead : lead & (0xFF >> (length + 1));
        for (std::size_t k = 1; k < length; ++k) code = code << 6 | (text[i + k] & 0x3F);
        result.emplace_back(text.substr(i, length), code);
        i += length;
    }
    return result;
}

// Japonais et chinois : une ligne peut se couper entre deux caractères, sauf avant une ponctuation.
bool ideograph(Uint32 code) { return (code >= 0x2E80 && code <= 0x9FFF) || (code >= 0xF900 && code <= 0xFAFF) || (code >= 0xFF00 && code <= 0xFFEF); }
bool staysBehind(const std::string& character) {
    static const std::string list = "、。，．！？：；）」』】》〉ー…・ぁぃぅぇぉっゃゅょァィゥェォッャュョ”’%),.!?:;";
    return list.find(character) != std::string::npos;
}
bool staysAhead(const std::string& character) {
    static const std::string list = "（「『【《〈“‘(";
    return list.find(character) != std::string::npos;
}

}  // namespace

// Découpe un texte par police : une seule pour tout le texte si possible, sinon caractère par caractère.
std::vector<std::pair<TTF_Font*, std::string>> Gfx::runs(const std::string& value, int size, bool bold) {
    const int count = static_cast<int>(systemFonts_.size()) + 1;
    TTF_Font* const own = font(size, bold);
    if (own == nullptr) return {};
    if (std::all_of(value.begin(), value.end(), [](char c) { return static_cast<unsigned char>(c) < 0x80; })) return {{own, value}};
    const auto letters = characters(value);
    for (int source = 0; source < count; ++source) {
        TTF_Font* face = font(size, bold, source);
        if (face != nullptr && std::all_of(letters.begin(), letters.end(), [face](const auto& letter) { return TTF_GlyphIsProvided32(face, letter.second) != 0; })) return {{face, value}};
    }
    std::vector<std::pair<TTF_Font*, std::string>> result;
    for (const auto& [text, code] : letters) {
        TTF_Font* chosen = own;
        for (int source = 0; source < count; ++source) {
            TTF_Font* face = font(size, bold, source);
            if (face == nullptr || TTF_GlyphIsProvided32(face, code) == 0) continue;
            chosen = face;
            break;
        }
        if (result.empty() || result.back().first != chosen) result.emplace_back(chosen, text);
        else result.back().second += text;
    }
    return result;
}

const Gfx::Label& Gfx::label(const std::string& value, int size, bool bold) {
    Label& entry = labels_[std::to_string(size) + (bold ? "b" : "r") + value];
    entry.lastUsed = SDL_GetTicks();
    if (entry.texture != nullptr || value.empty()) return entry;
    std::vector<std::pair<SDL_Surface*, int>> parts;  // et leur ligne de base
    int width = 0, above = 0, below = 0;
    for (const auto& [face, text] : runs(value, size, bold)) {
        SDL_Surface* surface = TTF_RenderUTF8_Blended(face, text.c_str(), {255, 255, 255, 255});
        if (surface == nullptr) continue;
        const int ascent = TTF_FontAscent(face);
        parts.emplace_back(surface, ascent);
        width += surface->w;
        above = std::max(above, ascent);
        below = std::max(below, surface->h - ascent);
    }
    if (parts.empty()) return entry;
    SDL_Surface* whole = parts.size() == 1 ? parts.front().first : SDL_CreateRGBSurfaceWithFormat(0, width, above + below, 32, SDL_PIXELFORMAT_ARGB8888);
    if (parts.size() > 1 && whole != nullptr) {
        int x = 0;
        for (const auto& [surface, ascent] : parts) {
            SDL_Rect target{x, above - ascent, surface->w, surface->h};
            SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_NONE);
            SDL_BlitSurface(surface, nullptr, whole, &target);
            x += surface->w;
        }
    }
    if (whole != nullptr) {
        entry.texture = SDL_CreateTextureFromSurface(renderer_, whole);
        entry.width = static_cast<int>(std::lround(whole->w / scale_));
        entry.height = static_cast<int>(std::lround(whole->h / scale_));
        // Même ligne de base quelle que soit la police.
        entry.top = static_cast<int>(std::lround((TTF_FontAscent(font(size, bold)) - above) / scale_));
    }
    for (const auto& [surface, ascent] : parts) if (surface != whole) SDL_FreeSurface(surface);
    SDL_FreeSurface(whole);
    return entry;
}

int Gfx::measure(const std::string& value, int size, bool bold) {
    if (widths_.size() > 6000) widths_.clear();
    const auto [place, added] = widths_.try_emplace(std::to_string(size) + (bold ? "b" : "r") + value, 0);
    if (!added) return place->second;
    int total = 0;
    for (const auto& [face, text] : runs(value, size, bold)) {
        int width = 0;
        if (TTF_SizeUTF8(face, text.c_str(), &width, nullptr) == 0) total += width;
    }
    return place->second = static_cast<int>(std::lround(total / scale_));
}

int Gfx::textWidth(const std::string& value, int size, bool bold) { return measure(tr(value), size, bold); }

int Gfx::text(const std::string& value, int x, int y, int size, SDL_Color color, Align align, bool bold, int maxWidth) {
    return write(tr(value), x, y, size, color, align, bold, maxWidth);
}

int Gfx::write(const std::string& value, int x, int y, int size, SDL_Color color, Align align,
               bool bold, int maxWidth) {
    if (value.empty()) return 0;
    std::string shown = value;
    // Trop long : on réduit un peu, puis on coupe.
    if (maxWidth > 0) {
        const int wanted = size, smallest = std::min(size, std::max(13, size * 7 / 10));
        while (size > smallest && measure(shown, size, bold) > maxWidth) --size;
        y += (wanted - size) * 6 / 10;
    }
    if (maxWidth > 0 && measure(shown, size, bold) > maxWidth) {
        while (!shown.empty() && measure(shown + "...", size, bold) > maxWidth) {
            while (!shown.empty() && (static_cast<unsigned char>(shown.back()) & 0xC0) == 0x80) shown.pop_back();
            if (!shown.empty()) shown.pop_back();
        }
        while (!shown.empty() && shown.back() == ' ') shown.pop_back();
        shown += "...";
    }
    const Label& entry = label(shown, size, bold);
    if (entry.texture == nullptr) return 0;
    if (align == Align::Center) x -= entry.width / 2;
    if (align == Align::Right) x -= entry.width;
    tint(entry.texture, color);
    const SDL_Rect target{x, y + entry.top, entry.width, entry.height};
    SDL_RenderCopy(renderer_, entry.texture, nullptr, &target);
    // Un texte coupé exprès par une liste qui défile n'est pas un défaut.
    if (audit != nullptr && SDL_RenderIsClipEnabled(renderer_) == SDL_FALSE) audit->push_back({{x, y, entry.width, size * 5 / 4}, shown, shown != value});
    return entry.width;
}

std::vector<std::string> Gfx::wrap(const std::string& value, int width, int size) {
    // Morceaux insécables, avec l'espace qui les précède.
    std::vector<std::pair<std::string, bool>> pieces;
    bool space = false, glued = false, previous = false;
    for (const auto& [text, code] : characters(value)) {
        if (code == ' ') {
            space = true;
            continue;
        }
        const bool wide = ideograph(code);
        const bool breaks = pieces.empty() || space || ((wide || previous) && !glued && !staysBehind(text));
        if (breaks) pieces.emplace_back(text, space);
        else pieces.back().first += text;
        space = false;
        glued = staysAhead(text);
        previous = wide;
    }
    std::vector<std::string> lines;
    std::string line;
    for (const auto& [text, spaced] : pieces) {
        const std::string longer = line.empty() ? text : line + (spaced ? " " : "") + text;
        if (!line.empty() && measure(longer, size, false) > width) {
            lines.push_back(line);
            line = text;
        } else {
            line = longer;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

int Gfx::paragraphHeight(const std::string& value, int width, int size) {
    return static_cast<int>(wrap(tr(value), width, size).size()) * (size + size / 3);
}

int Gfx::paragraph(const std::string& value, int x, int y, int width, int size, SDL_Color color, int maxHeight) {
    const std::string shown = tr(value);
    std::vector<std::string> lines = wrap(shown, width, size);
    while (maxHeight > 0 && size > 13 && static_cast<int>(lines.size()) * (size + size / 3) > maxHeight) lines = wrap(shown, width, --size);
    const int step = size + size / 3;
    int height = 0;
    for (const std::string& line : lines) {
        write(line, x, y + height, size, color, Align::Left, false, 0);
        height += step;
    }
    return height;
}

void Gfx::piece(chess::Piece piece, const SDL_Rect& rect, Uint8 alpha) {
    if (piece.type == chess::PieceType::Empty) return;
    SDL_Texture* texture = pieces_[piece.color == chess::Color::White ? 0 : 1]
                                  [static_cast<int>(piece.type) - 1];
    SDL_SetTextureAlphaMod(texture, alpha);
    SDL_RenderCopy(renderer_, texture, nullptr, &rect);
}

void Gfx::squares(const SDL_Rect& rect, SDL_Color light, SDL_Color dark) {
    const int size = rect.w / 8;
    fill(rect, light);
    for (int i = 0; i < 64; ++i) {
        if ((i / 8 + i % 8) % 2 == 1) fill({rect.x + i % 8 * size, rect.y + i / 8 * size, size, size}, dark);
    }
}

void Gfx::board(const SDL_Rect& rect) {
    if (board_ != nullptr) SDL_RenderCopy(renderer_, board_, nullptr, &rect);
    else squares(rect, lightSquare(), darkSquare());
}

void Gfx::board(const SDL_Rect& rect, const BoardStyle& style) {
    if (style.textured) image(std::string("boards/") + style.key, rect);
    else if (&style == &boardStyles().front()) squares(rect, theme_->light, theme_->dark);
    else squares(rect, style.light, style.dark);
}
