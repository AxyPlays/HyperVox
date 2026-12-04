#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int screenWidth = 960;
constexpr int screenHeight = 540;
constexpr int worldWidth = 64;
constexpr int worldDepth = 64;
constexpr int worldHeight = 32;
constexpr double pi = 3.14159265358979323846;

constexpr std::size_t keyCount = 65536;
constexpr std::size_t keyEscape = 256;
constexpr std::size_t keySpace = 32;
constexpr std::size_t keyF1 = 257;
constexpr std::size_t keyShiftLeft = 258;
constexpr std::size_t keyShiftRight = 259;
constexpr std::size_t keyUpperW = 'W';
constexpr std::size_t keyUpperA = 'A';
constexpr std::size_t keyUpperS = 'S';
constexpr std::size_t keyUpperD = 'D';

struct Vec3 {
    double x{};
    double y{};
    double z{};

    Vec3 operator+(const Vec3& other) const { return {x + other.x, y + other.y, z + other.z}; }
    Vec3 operator-(const Vec3& other) const { return {x - other.x, y - other.y, z - other.z}; }
    Vec3 operator*(double scale) const { return {x * scale, y * scale, z * scale}; }
};

enum class Block : std::uint8_t {
    Air,
    Grass,
    Dirt,
    Stone,
    Sand,
    Wood,
    Leaves,
    CoalOre,
    IronOre,
    Planks,
    Cobblestone
};

constexpr std::array<Block, 9> hotbarBlocks{
    Block::Grass, Block::Dirt, Block::Stone, Block::Wood, Block::Leaves,
    Block::Planks, Block::Cobblestone, Block::CoalOre, Block::IronOre
};

constexpr std::array<const char*, 9> blockNames{
    "Grass", "Dirt", "Stone", "Log", "Leaves",
    "Planks", "Cobblestone", "Coal Ore", "Iron Ore"
};

struct Color {
    int r{};
    int g{};
    int b{};
};

Color blend(Color from, Color to, double amount) {
    amount = std::clamp(amount, 0.0, 1.0);
    return {
        static_cast<int>(from.r + (to.r - from.r) * amount),
        static_cast<int>(from.g + (to.g - from.g) * amount),
        static_cast<int>(from.b + (to.b - from.b) * amount)
    };
}

Color multiply(Color color, double amount) {
    return {
        std::clamp(static_cast<int>(color.r * amount), 0, 255),
        std::clamp(static_cast<int>(color.g * amount), 0, 255),
        std::clamp(static_cast<int>(color.b * amount), 0, 255)
    };
}

std::uint32_t hash(int x, int y, int z) {
    std::uint32_t value = static_cast<std::uint32_t>(x) * 0x8da6b343U;
    value ^= static_cast<std::uint32_t>(y) * 0xd8163841U;
    value ^= static_cast<std::uint32_t>(z) * 0xcb1ab31fU;
    value ^= value >> 13;
    value *= 0x85ebca6bU;
    value ^= value >> 16;
    return value;
}

bool solid(Block block) {
    return block != Block::Air;
}

class World {
public:
    World() : blocks_(worldWidth * worldHeight * worldDepth, Block::Air) {
        generate();
    }

    Block get(int x, int y, int z) const {
        if (x < 0 || x >= worldWidth || z < 0 || z >= worldDepth || y < 0 || y >= worldHeight) {
            return Block::Air;
        }
        return blocks_[index(x, y, z)];
    }

    void set(int x, int y, int z, Block block) {
        if (x >= 0 && x < worldWidth && z >= 0 && z < worldDepth && y >= 0 && y < worldHeight) {
            blocks_[index(x, y, z)] = block;
        }
    }

    int surfaceHeight(int x, int z) const {
        for (int y = worldHeight - 1; y >= 0; --y) {
            if (get(x, y, z) != Block::Air && get(x, y, z) != Block::Leaves) {
                return y;
            }
        }
        return 0;
    }

private:
    static std::size_t index(int x, int y, int z) {
        return (static_cast<std::size_t>(x) * worldHeight + y) * worldDepth + z;
    }

    void generate() {
        for (int x = 0; x < worldWidth; ++x) {
            for (int z = 0; z < worldDepth; ++z) {
                const double hills = std::sin(x * 0.19) * 1.7 + std::cos(z * 0.16) * 1.5
                    + std::sin((x + z) * 0.11) * 1.2;
                const int surface = std::clamp(7 + static_cast<int>(std::round(hills)), 4, 12);
                for (int y = 0; y <= surface; ++y) {
                    if (y == 0) {
                        set(x, y, z, Block::Stone);
                    } else if (y == surface) {
                        set(x, y, z, Block::Grass);
                    } else if (y >= surface - 3) {
                        set(x, y, z, Block::Dirt);
                    } else if ((hash(x, y, z) % 97) == 0) {
                        set(x, y, z, Block::IronOre);
                    } else if ((hash(x, y, z) % 19) == 0) {
                        set(x, y, z, Block::CoalOre);
                    } else {
                        set(x, y, z, Block::Stone);
                    }
                }

                if (x < 3 || x >= worldWidth - 3 || z < 3 || z >= worldDepth - 3
                    || hash(x, 31, z) % 43 != 0) {
                    continue;
                }

                const int trunkHeight = 3 + static_cast<int>(hash(x, 19, z) % 3);
                for (int y = surface + 1; y <= surface + trunkHeight && y < worldHeight - 2; ++y) {
                    set(x, y, z, Block::Wood);
                }
                const int crown = surface + trunkHeight;
                for (int dx = -2; dx <= 2; ++dx) {
                    for (int dz = -2; dz <= 2; ++dz) {
                        for (int dy = -1; dy <= 2; ++dy) {
                            if (std::abs(dx) + std::abs(dz) + std::max(0, dy - 1) > 4) {
                                continue;
                            }
                            const int leafX = x + dx;
                            const int leafY = crown + dy;
                            const int leafZ = z + dz;
                            if (get(leafX, leafY, leafZ) == Block::Air) {
                                set(leafX, leafY, leafZ, Block::Leaves);
                            }
                        }
                    }
                }
            }
        }
    }

    std::vector<Block> blocks_;
};

std::string readPpmToken(std::istream& input) {
    while (true) {
        input >> std::ws;
        if (input.peek() != '#') break;
        std::string comment;
        std::getline(input, comment);
    }

    std::string token;
    if (!(input >> token)) {
        throw std::runtime_error("Unexpected end of texture palette.");
    }
    return token;
}

int readPpmInteger(std::istream& input) {
    const std::string token = readPpmToken(input);
    std::size_t parsed = 0;
    const int value = std::stoi(token, &parsed);
    if (parsed != token.size()) {
        throw std::runtime_error("Invalid number in texture palette.");
    }
    return value;
}

std::array<Color, 9> loadTexturePalette(const std::filesystem::path& executablePath) {
    const std::filesystem::path executableDirectory =
        std::filesystem::absolute(executablePath).parent_path();
    const std::array<std::filesystem::path, 4> candidates{
        std::filesystem::current_path() / "textures/blocks.ppm",
        executableDirectory / "textures/blocks.ppm",
        executableDirectory.parent_path() / "textures/blocks.ppm",
        std::filesystem::path(HYPERVOX_SOURCE_DIR) / "textures/blocks.ppm"
    };

    std::ifstream input;
    std::filesystem::path loadedPath;
    for (const auto& candidate : candidates) {
        input.open(candidate);
        if (input) {
            loadedPath = candidate;
            break;
        }
        input.clear();
    }
    if (!input) {
        throw std::runtime_error("Could not find textures/blocks.ppm beside the executable or in the source tree.");
    }

    if (readPpmToken(input) != "P3") {
        throw std::runtime_error("Texture palette must use the plain-text PPM (P3) format: "
                                 + loadedPath.string());
    }
    const int width = readPpmInteger(input);
    const int height = readPpmInteger(input);
    const int maxValue = readPpmInteger(input);
    if (width != 3 || height != 3 || maxValue < 1 || maxValue > 255) {
        throw std::runtime_error("Texture palette must be a 3x3 PPM with a maximum channel value of 255 or less: "
                                 + loadedPath.string());
    }

    std::array<Color, 9> palette{};
    for (Color& color : palette) {
        color = {readPpmInteger(input), readPpmInteger(input), readPpmInteger(input)};
        if (color.r < 0 || color.r > maxValue || color.g < 0 || color.g > maxValue
            || color.b < 0 || color.b > maxValue) {
            throw std::runtime_error("Texture palette contains a color outside its declared range: "
                                     + loadedPath.string());
        }
        color = {
            color.r * 255 / maxValue,
            color.g * 255 / maxValue,
            color.b * 255 / maxValue
        };
    }
    return palette;
}

struct CameraVertex {
    double x{};
    double y{};
    double z{};
    double u{};
    double v{};
};

struct ScreenVertex {
    double x{};
    double y{};
    double inverseDepth{};
    double uOverDepth{};
    double vOverDepth{};
};

struct Face {
    int neighborX;
    int neighborY;
    int neighborZ;
    int normalX;
    int normalY;
    int normalZ;
    std::array<std::array<int, 3>, 4> corners;
};

constexpr std::array<Face, 6> faces{{
    {1, 0, 0, 1, 0, 0, {{{1,0,0},{1,1,0},{1,1,1},{1,0,1}}}},
    {-1, 0, 0, -1, 0, 0, {{{0,0,1},{0,1,1},{0,1,0},{0,0,0}}}},
    {0, 1, 0, 0, 1, 0, {{{0,1,1},{1,1,1},{1,1,0},{0,1,0}}}},
    {0, -1, 0, 0, -1, 0, {{{0,0,0},{1,0,0},{1,0,1},{0,0,1}}}},
    {0, 0, 1, 0, 0, 1, {{{1,0,1},{1,1,1},{0,1,1},{0,0,1}}}},
    {0, 0, -1, 0, 0, -1, {{{0,0,0},{0,1,0},{1,1,0},{1,0,0}}}}
}};

struct Hit {
    int x{};
    int y{};
    int z{};
    int previousX{};
    int previousY{};
    int previousZ{};
    Block block{Block::Air};
};

class Game {
public:
    explicit Game(const std::filesystem::path& executablePath)
        : world_(), blockPalette_(loadTexturePalette(executablePath)),
             colorBuffer_(screenWidth * screenHeight),
             depthBuffer_(screenWidth * screenHeight) {
        player_.x = 32.0;
        player_.z = 32.0;
        player_.y = world_.surfaceHeight(32, 32) + 1.0;
    }

    bool selfTest() {
        if (!solid(world_.get(32, world_.surfaceHeight(32, 32), 32))) {
            std::cerr << "World generation failed: player spawn has no ground.\n";
            return false;
        }

        const Vec3 origin{32.5, world_.surfaceHeight(32, 32) + 2.0, 32.5};
        const auto hit = raycast(origin, {0.0, -1.0, 0.0}, 6.0);
        if (!hit || hit->block == Block::Air) {
            std::cerr << "Voxel raycast failed to find the ground.\n";
            return false;
        }

        for (int x = 31; x <= 34; ++x) {
            world_.set(x, 20, 30, Block::Air);
        }
        world_.set(34, 20, 30, Block::Planks);
        const auto placementHit = raycast({31.5, 20.5, 30.5}, {1.0, 0.0, 0.0}, 4.0);
        if (!placementHit || placementHit->x != 34 || placementHit->previousX != 33
            || placementHit->block != Block::Planks) {
            std::cerr << "Voxel raycast failed to find a placement surface.\n";
            return false;
        }
        world_.set(placementHit->previousX, placementHit->previousY, placementHit->previousZ,
                   hotbarBlocks[0]);
        if (world_.get(33, 20, 30) != Block::Grass) {
            std::cerr << "Block placement failed.\n";
            return false;
        }
        world_.set(placementHit->x, placementHit->y, placementHit->z, Block::Air);
        if (world_.get(34, 20, 30) != Block::Air) {
            std::cerr << "Block breaking failed.\n";
            return false;
        }

        std::cout << "HyperVox self-test passed: terrain generation, voxel raycasting, "
                     "block placement and block removal.\n";
        return true;
    }

    int run() {
#ifdef _WIN32
        if (!initializeWindow()) return 1;
#else
        display_ = XOpenDisplay(nullptr);
        if (!display_) {
            std::cerr << "Could not open an X11 display. Run this game from a desktop session, "
                         "or use --self-test to check the game without a display.\n";
            return 1;
        }

        const int screen = DefaultScreen(display_);
        const Window root = RootWindow(display_, screen);
        window_ = XCreateSimpleWindow(display_, root, 0, 0, screenWidth, screenHeight, 0,
                                      BlackPixel(display_, screen), BlackPixel(display_, screen));
        XStoreName(display_, window_, "HyperVox | A tiny voxel sandbox");
        XSelectInput(display_, window_, ExposureMask | KeyPressMask | KeyReleaseMask |
                     ButtonPressMask | PointerMotionMask | StructureNotifyMask);
        XMapWindow(display_, window_);
        gc_ = XCreateGC(display_, window_, 0, nullptr);
        createCursor();
        grabMouse();
        image_ = XCreateImage(display_, DefaultVisual(display_, screen),
                              static_cast<unsigned int>(DefaultDepth(display_, screen)),
                              ZPixmap, 0, nullptr, screenWidth, screenHeight, 32, 0);
        if (!image_) {
            std::cerr << "Could not create an X11 image for the game renderer.\n";
            XCloseDisplay(display_);
            return 1;
        }
        image_->data = static_cast<char*>(std::calloc(
            static_cast<std::size_t>(image_->bytes_per_line), screenHeight));
        if (!image_->data) {
            std::cerr << "Could not allocate the game screen buffer.\n";
            image_->f.destroy_image(image_);
            XCloseDisplay(display_);
            return 1;
        }
#endif

        auto lastFrame = std::chrono::steady_clock::now();
        bool running = true;
        while (running) {
            processEvents(running);
            const auto now = std::chrono::steady_clock::now();
            const double dt = std::clamp(std::chrono::duration<double>(now - lastFrame).count(), 0.0, 0.05);
            lastFrame = now;
            update(dt);
            render();
            present();
        }

#ifdef _WIN32
        cleanupWindow();
#else
        image_->f.destroy_image(image_);
        XFreeCursor(display_, cursor_);
        XFreeGC(display_, gc_);
        XDestroyWindow(display_, window_);
        XCloseDisplay(display_);
#endif
        return 0;
    }

private:
    struct Player {
        double x{};
        double y{};
        double z{};
        double velocityY{};
        double yaw{};
        double pitch{};
        bool grounded{};
    };

    World world_;
    std::array<Color, 9> blockPalette_;
    Player player_;
#ifdef _WIN32
    HWND window_{};
    HDC deviceContext_{};
    BITMAPINFO bitmapInfo_{};
    HCURSOR cursor_{};
    bool windowShouldClose_{};
#else
    Display* display_{};
    Window window_{};
    GC gc_{};
    XImage* image_{};
    Cursor cursor_{};
#endif
    std::array<bool, 65536> keys_{};
    std::vector<std::uint32_t> colorBuffer_;
    std::vector<double> depthBuffer_;
    int selectedSlot_{};
    bool mouseCaptured_{};
    bool leftMouseDown_{};
    bool rightMouseDown_{};
    bool showHelp_{true};

    static std::uint32_t rgb(Color color) {
        return (static_cast<std::uint32_t>(std::clamp(color.r, 0, 255)) << 16)
            | (static_cast<std::uint32_t>(std::clamp(color.g, 0, 255)) << 8)
            | static_cast<std::uint32_t>(std::clamp(color.b, 0, 255));
    }

    Color materialColor(Block block, int faceIndex) const {
        switch (block) {
            case Block::Grass: return blockPalette_[faceIndex == 2 ? 0 : 1];
            case Block::Dirt: return blockPalette_[1];
            case Block::Stone: return blockPalette_[2];
            case Block::Wood: return blockPalette_[3];
            case Block::Leaves: return blockPalette_[4];
            case Block::Planks: return blockPalette_[5];
            case Block::Cobblestone: return blockPalette_[6];
            case Block::CoalOre: return blockPalette_[7];
            case Block::IronOre: return blockPalette_[8];
            case Block::Sand: return {213, 194, 136};
            default: return {255, 0, 255};
        }
    }

    Color sampleTexture(Block block, int faceIndex, int x, int y, int z, int u, int v) const {
        Color color = materialColor(block, faceIndex);
        const std::uint32_t variation = hash(x * 8 + u, y * 8 + v, z * 8 + faceIndex);
        const int grain = static_cast<int>(variation & 15U) - 7;
        color = multiply(color, 1.0 + grain / 220.0);

        switch (block) {
            case Block::Grass:
                if (faceIndex == 2 && variation % 17U == 0) color = multiply(color, 0.76);
                break;
            case Block::Dirt:
            case Block::Sand:
                if (variation % 9U == 0) color = multiply(color, 0.78);
                break;
            case Block::Stone:
                if (variation % 13U == 0) color = multiply(color, 0.76);
                break;
            case Block::Wood:
                if (faceIndex == 2 || faceIndex == 3) {
                    if ((std::abs(u - 4) + std::abs(v - 4)) % 4 == 0) color = multiply(color, 0.78);
                } else if (u == 0 || u == 3 || u == 7) {
                    color = multiply(color, 0.76);
                }
                break;
            case Block::Leaves:
                if (variation % 5U == 0) color = multiply(color, 0.72);
                break;
            case Block::Planks:
                if (v == 0 || v == 7) color = multiply(color, 0.72);
                break;
            case Block::Cobblestone:
                if (u == 0 || u == 7 || ((v + static_cast<int>(hash(x, y, z) & 1U)) % 8 == 0)) {
                    color = multiply(color, 0.68);
                }
                break;
            case Block::CoalOre:
                if (variation % 8U == 0) color = {47, 51, 54};
                break;
            case Block::IronOre:
                if (variation % 8U == 0) color = {205, 154, 111};
                break;
            default:
                break;
        }
        return color;
    }

    static double faceLighting(const Face& face) {
        constexpr double sunX = -0.46;
        constexpr double sunY = 0.83;
        constexpr double sunZ = -0.32;
        constexpr double sunLength = 0.998;
        const double diffuse = std::max(
            (face.normalX * sunX + face.normalY * sunY + face.normalZ * sunZ) / sunLength, 0.0);
        return 0.58 + 0.58 * diffuse;
    }

    Color blockIconColor(Block block, int faceIndex, int x, int y, int z) const {
        return multiply(sampleTexture(block, faceIndex, x, y, z, 4, 4),
                        faceLighting(faces[faceIndex]));
    }

    Vec3 lookDirection() const {
        const double cosinePitch = std::cos(player_.pitch);
        return {
            std::sin(player_.yaw) * cosinePitch,
            std::sin(player_.pitch),
            std::cos(player_.yaw) * cosinePitch
        };
    }

    std::optional<Hit> raycast(Vec3 origin, Vec3 direction, double reach) const {
        int x = static_cast<int>(std::floor(origin.x));
        int y = static_cast<int>(std::floor(origin.y));
        int z = static_cast<int>(std::floor(origin.z));
        const int stepX = direction.x > 0.0 ? 1 : (direction.x < 0.0 ? -1 : 0);
        const int stepY = direction.y > 0.0 ? 1 : (direction.y < 0.0 ? -1 : 0);
        const int stepZ = direction.z > 0.0 ? 1 : (direction.z < 0.0 ? -1 : 0);
        const double infinity = std::numeric_limits<double>::infinity();
        const double deltaX = stepX == 0 ? infinity : std::abs(1.0 / direction.x);
        const double deltaY = stepY == 0 ? infinity : std::abs(1.0 / direction.y);
        const double deltaZ = stepZ == 0 ? infinity : std::abs(1.0 / direction.z);
        double maxX = stepX > 0 ? (std::floor(origin.x) + 1.0 - origin.x) * deltaX
                                : (origin.x - std::floor(origin.x)) * deltaX;
        double maxY = stepY > 0 ? (std::floor(origin.y) + 1.0 - origin.y) * deltaY
                                : (origin.y - std::floor(origin.y)) * deltaY;
        double maxZ = stepZ > 0 ? (std::floor(origin.z) + 1.0 - origin.z) * deltaZ
                                : (origin.z - std::floor(origin.z)) * deltaZ;
        int previousX = x;
        int previousY = y;
        int previousZ = z;

        for (int step = 0; step < 256; ++step) {
            const Block block = world_.get(x, y, z);
            if (solid(block)) {
                return Hit{x, y, z, previousX, previousY, previousZ, block};
            }
            previousX = x;
            previousY = y;
            previousZ = z;
            if (maxX < maxY && maxX < maxZ) {
                if (maxX > reach) break;
                x += stepX;
                maxX += deltaX;
            } else if (maxY < maxZ) {
                if (maxY > reach) break;
                y += stepY;
                maxY += deltaY;
            } else {
                if (maxZ > reach) break;
                z += stepZ;
                maxZ += deltaZ;
            }
        }
        return std::nullopt;
    }

    bool collides(double x, double feetY, double z) const {
        constexpr double radius = 0.28;
        constexpr double height = 1.8;
        for (int bx = static_cast<int>(std::floor(x - radius)); bx <= static_cast<int>(std::floor(x + radius)); ++bx) {
            for (int by = static_cast<int>(std::floor(feetY)); by <= static_cast<int>(std::floor(feetY + height)); ++by) {
                for (int bz = static_cast<int>(std::floor(z - radius)); bz <= static_cast<int>(std::floor(z + radius)); ++bz) {
                    if (solid(world_.get(bx, by, bz))) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void keyEvent(std::size_t key, bool pressed, bool& running) {
        if (key >= keys_.size()) return;
        const bool wasPressed = keys_[key];
        keys_[key] = pressed;
        if (!pressed || wasPressed) return;

        if (key == keyEscape) {
            if (mouseCaptured_) {
                releaseMouse();
            } else {
                running = false;
            }
        } else if (key == keyF1) {
            showHelp_ = !showHelp_;
        }
    }

#ifdef _WIN32
    static std::size_t mapWindowsKey(WPARAM key) {
        if (key >= 'A' && key <= 'Z') return key + ('a' - 'A');
        if (key >= '1' && key <= '9') return key;
        switch (key) {
            case VK_ESCAPE: return keyEscape;
            case VK_SPACE: return keySpace;
            case VK_F1: return keyF1;
            case VK_LSHIFT: return keyShiftLeft;
            case VK_RSHIFT: return keyShiftRight;
            case VK_SHIFT: return keyShiftLeft;
            default: return keyCount;
        }
    }

    static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        Game* game = reinterpret_cast<Game*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            game = static_cast<Game*>(create->lpCreateParams);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(game));
            game->window_ = window;
        }
        if (game) return game->handleWindowMessage(message, wParam, lParam);
        return DefWindowProcW(window, message, wParam, lParam);
    }

    LRESULT handleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
            case WM_CLOSE:
                windowShouldClose_ = true;
                return 0;
            case WM_DESTROY:
                windowShouldClose_ = true;
                PostQuitMessage(0);
                return 0;
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN: {
                bool running = true;
                keyEvent(mapWindowsKey(wParam), true, running);
                if (!running) windowShouldClose_ = true;
                return message == WM_SYSKEYDOWN
                    ? DefWindowProcW(window_, message, wParam, lParam)
                    : 0;
            }
            case WM_KEYUP:
            case WM_SYSKEYUP: {
                bool running = true;
                keyEvent(mapWindowsKey(wParam), false, running);
                return message == WM_SYSKEYUP
                    ? DefWindowProcW(window_, message, wParam, lParam)
                    : 0;
            }
            case WM_MOUSEMOVE:
                if (mouseCaptured_) {
                    const int x = static_cast<short>(LOWORD(lParam));
                    const int y = static_cast<short>(HIWORD(lParam));
                    const int dx = x - screenWidth / 2;
                    const int dy = y - screenHeight / 2;
                    if (dx != 0 || dy != 0) {
                        player_.yaw += dx * 0.0025;
                        player_.pitch = std::clamp(player_.pitch - dy * 0.0025, -1.45, 1.45);
                        POINT center{screenWidth / 2, screenHeight / 2};
                        ClientToScreen(window_, &center);
                        SetCursorPos(center.x, center.y);
                    }
                }
                return 0;
            case WM_LBUTTONDOWN:
                if (!mouseCaptured_) grabMouse();
                else leftMouseDown_ = true;
                return 0;
            case WM_LBUTTONUP:
                leftMouseDown_ = false;
                return 0;
            case WM_RBUTTONDOWN:
                if (!mouseCaptured_) grabMouse();
                else rightMouseDown_ = true;
                return 0;
            case WM_RBUTTONUP:
                rightMouseDown_ = false;
                return 0;
            case WM_MOUSEWHEEL:
                selectedSlot_ = (selectedSlot_ + (GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 8 : 1)) % 9;
                return 0;
            case WM_SETFOCUS:
                return 0;
            case WM_KILLFOCUS:
                releaseMouse();
                keys_.fill(false);
                leftMouseDown_ = false;
                rightMouseDown_ = false;
                return 0;
            case WM_SETCURSOR:
                if (mouseCaptured_) {
                    SetCursor(cursor_);
                    return TRUE;
                }
                break;
            case WM_ERASEBKGND:
                return 1;
            case WM_PAINT: {
                PAINTSTRUCT paint{};
                BeginPaint(window_, &paint);
                EndPaint(window_, &paint);
                return 0;
            }
            default:
                break;
        }
        return DefWindowProcW(window_, message, wParam, lParam);
    }

    bool initializeWindow() {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSW windowClass{};
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = windowProcedure;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.lpszClassName = L"HyperVoxWindowClass";
        if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            std::cerr << "Could not register the HyperVox window class.\n";
            return false;
        }

        const DWORD style = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
        RECT bounds{0, 0, screenWidth, screenHeight};
        AdjustWindowRect(&bounds, style, FALSE);
        window_ = CreateWindowExW(0, windowClass.lpszClassName, L"HyperVox | A tiny voxel sandbox",
                                  style, CW_USEDEFAULT, CW_USEDEFAULT,
                                  bounds.right - bounds.left, bounds.bottom - bounds.top,
                                  nullptr, nullptr, instance, this);
        if (!window_) {
            std::cerr << "Could not create the HyperVox window.\n";
            return false;
        }

        deviceContext_ = GetDC(window_);
        if (!deviceContext_) {
            std::cerr << "Could not acquire a Windows graphics context.\n";
            DestroyWindow(window_);
            window_ = nullptr;
            return false;
        }

        bitmapInfo_.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo_.bmiHeader.biWidth = screenWidth;
        bitmapInfo_.bmiHeader.biHeight = -screenHeight;
        bitmapInfo_.bmiHeader.biPlanes = 1;
        bitmapInfo_.bmiHeader.biBitCount = 32;
        bitmapInfo_.bmiHeader.biCompression = BI_RGB;

        const BYTE cursorMask[2]{0xff, 0xff};
        const BYTE cursorImage[2]{0, 0};
        cursor_ = CreateCursor(instance, 0, 0, 1, 1, cursorMask, cursorImage);
        ShowWindow(window_, SW_SHOW);
        UpdateWindow(window_);
        SetForegroundWindow(window_);
        SetFocus(window_);
        grabMouse();
        return true;
    }

    void grabMouse() {
        if (mouseCaptured_) return;
        mouseCaptured_ = true;
        SetCapture(window_);
        RECT bounds{};
        GetClientRect(window_, &bounds);
        POINT topLeft{bounds.left, bounds.top};
        POINT bottomRight{bounds.right, bounds.bottom};
        ClientToScreen(window_, &topLeft);
        ClientToScreen(window_, &bottomRight);
        bounds = {topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
        ClipCursor(&bounds);
        SetCursor(cursor_);
        POINT center{screenWidth / 2, screenHeight / 2};
        ClientToScreen(window_, &center);
        SetCursorPos(center.x, center.y);
    }

    void releaseMouse() {
        if (!mouseCaptured_) return;
        mouseCaptured_ = false;
        ClipCursor(nullptr);
        if (GetCapture() == window_) ReleaseCapture();
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }

    void processEvents(bool& running) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                running = false;
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        running = running && !windowShouldClose_;
    }

    void cleanupWindow() {
        releaseMouse();
        if (cursor_) DestroyCursor(cursor_);
        if (deviceContext_) ReleaseDC(window_, deviceContext_);
        if (window_) DestroyWindow(window_);
    }
#else
    static std::size_t mapX11Key(KeySym symbol) {
        if (symbol >= XK_1 && symbol <= XK_9) return static_cast<std::size_t>(symbol);
        switch (symbol) {
            case XK_Escape: return keyEscape;
            case XK_space: return keySpace;
            case XK_F1: return keyF1;
            case XK_Shift_L: return keyShiftLeft;
            case XK_Shift_R: return keyShiftRight;
            case XK_w: return 'w';
            case XK_a: return 'a';
            case XK_s: return 's';
            case XK_d: return 'd';
            case XK_W: return keyUpperW;
            case XK_A: return keyUpperA;
            case XK_S: return keyUpperS;
            case XK_D: return keyUpperD;
            default: return keyCount;
        }
    }

    void createCursor() {
        const char empty = 0;
        Pixmap bitmap = XCreateBitmapFromData(display_, window_, &empty, 1, 1);
        XColor black{};
        cursor_ = XCreatePixmapCursor(display_, bitmap, bitmap, &black, &black, 0, 0);
        XFreePixmap(display_, bitmap);
    }

    void grabMouse() {
        if (mouseCaptured_) return;
        mouseCaptured_ = true;
        XGrabPointer(display_, window_, True,
                     PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
                     GrabModeAsync, GrabModeAsync, window_, cursor_, CurrentTime);
        XWarpPointer(display_, None, window_, 0, 0, 0, 0, screenWidth / 2, screenHeight / 2);
    }

    void releaseMouse() {
        if (!mouseCaptured_) return;
        mouseCaptured_ = false;
        XUngrabPointer(display_, CurrentTime);
    }

    void processEvents(bool& running) {
        while (XPending(display_)) {
            XEvent event{};
            XNextEvent(display_, &event);
            if (event.type == DestroyNotify) {
                running = false;
            } else if (event.type == KeyPress || event.type == KeyRelease) {
                keyEvent(mapX11Key(XLookupKeysym(&event.xkey, 0)), event.type == KeyPress, running);
            } else if (event.type == MotionNotify && mouseCaptured_) {
                const int dx = event.xmotion.x - screenWidth / 2;
                const int dy = event.xmotion.y - screenHeight / 2;
                if (dx != 0 || dy != 0) {
                    player_.yaw += dx * 0.0025;
                    player_.pitch = std::clamp(player_.pitch - dy * 0.0025, -1.45, 1.45);
                    XWarpPointer(display_, None, window_, 0, 0, 0, 0, screenWidth / 2, screenHeight / 2);
                }
            } else if (event.type == ButtonPress) {
                if (!mouseCaptured_) {
                    grabMouse();
                } else if (event.xbutton.button == Button1) {
                    leftMouseDown_ = true;
                } else if (event.xbutton.button == Button3) {
                    rightMouseDown_ = true;
                } else if (event.xbutton.button == Button4) {
                    selectedSlot_ = (selectedSlot_ + 8) % 9;
                } else if (event.xbutton.button == Button5) {
                    selectedSlot_ = (selectedSlot_ + 1) % 9;
                }
            } else if (event.type == ButtonRelease && mouseCaptured_) {
                if (event.xbutton.button == Button1) leftMouseDown_ = false;
                if (event.xbutton.button == Button3) rightMouseDown_ = false;
            }
        }

        for (int slot = 0; slot < 9; ++slot) {
            if (keys_[static_cast<std::size_t>('1' + slot)]) {
                selectedSlot_ = slot;
                keys_[static_cast<std::size_t>('1' + slot)] = false;
            }
        }
    }
#endif

    void update(double dt) {
        const double forwardInput = static_cast<double>(keys_['w'] || keys_[keyUpperW])
            - static_cast<double>(keys_['s'] || keys_[keyUpperS]);
        const double sideInput = static_cast<double>(keys_['d'] || keys_[keyUpperD])
            - static_cast<double>(keys_['a'] || keys_[keyUpperA]);
        double moveX = std::sin(player_.yaw) * forwardInput + std::cos(player_.yaw) * sideInput;
        double moveZ = std::cos(player_.yaw) * forwardInput - std::sin(player_.yaw) * sideInput;
        const double movementLength = std::hypot(moveX, moveZ);
        if (movementLength > 0.0) {
            moveX /= movementLength;
            moveZ /= movementLength;
        }
        const double speed = (keys_[keyShiftLeft] || keys_[keyShiftRight]) ? 8.0 : 5.2;
        const double horizontalStep = speed * dt;
        const int steps = std::max(1, static_cast<int>(std::ceil(horizontalStep / 0.12)));
        for (int step = 0; step < steps; ++step) {
            const double dx = moveX * horizontalStep / steps;
            const double dz = moveZ * horizontalStep / steps;
            if (!collides(player_.x + dx, player_.y, player_.z)) player_.x += dx;
            if (!collides(player_.x, player_.y, player_.z + dz)) player_.z += dz;
        }

        if (keys_[keySpace] && player_.grounded) {
            player_.velocityY = 8.4;
            player_.grounded = false;
        }
        player_.velocityY -= 22.0 * dt;
        const double verticalStep = player_.velocityY * dt;
        const int verticalSteps = std::max(1, static_cast<int>(std::ceil(std::abs(verticalStep) / 0.12)));
        player_.grounded = false;
        for (int step = 0; step < verticalSteps; ++step) {
            const double dy = verticalStep / verticalSteps;
            if (!collides(player_.x, player_.y + dy, player_.z)) {
                player_.y += dy;
            } else {
                if (dy < 0.0) player_.grounded = true;
                player_.velocityY = 0.0;
                break;
            }
        }
        if (player_.y < -4.0) {
            player_.x = 32.0;
            player_.z = 32.0;
            player_.y = world_.surfaceHeight(32, 32) + 1.0;
        }

        const Vec3 eye{player_.x, player_.y + 1.62, player_.z};
        const auto hit = raycast(eye, lookDirection(), 6.0);
        if (hit && leftMouseDown_) {
            world_.set(hit->x, hit->y, hit->z, Block::Air);
            leftMouseDown_ = false;
        } else if (hit && rightMouseDown_) {
            if (!collides(hit->previousX + 0.5, hit->previousY, hit->previousZ + 0.5)) {
                world_.set(hit->previousX, hit->previousY, hit->previousZ, hotbarBlocks[selectedSlot_]);
            }
            rightMouseDown_ = false;
        }
    }

    CameraVertex cameraTransform(Vec3 point, Vec3 eye) const {
        const Vec3 relative = point - eye;
        const double cosineYaw = std::cos(player_.yaw);
        const double sineYaw = std::sin(player_.yaw);
        const double horizontalX = relative.x * cosineYaw - relative.z * sineYaw;
        const double horizontalZ = relative.x * sineYaw + relative.z * cosineYaw;
        const double cosinePitch = std::cos(player_.pitch);
        const double sinePitch = std::sin(player_.pitch);
        return {
            horizontalX,
            relative.y * cosinePitch - horizontalZ * sinePitch,
            horizontalZ * cosinePitch + relative.y * sinePitch
        };
    }

    static std::vector<CameraVertex> clipNearPlane(const std::array<CameraVertex, 4>& vertices) {
        constexpr double nearPlane = 0.08;
        std::vector<CameraVertex> clipped;
        clipped.reserve(5);
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            const CameraVertex current = vertices[i];
            const CameraVertex next = vertices[(i + 1) % vertices.size()];
            const bool currentInside = current.z >= nearPlane;
            const bool nextInside = next.z >= nearPlane;
            if (currentInside) clipped.push_back(current);
            if (currentInside != nextInside) {
                const double amount = (nearPlane - current.z) / (next.z - current.z);
                clipped.push_back({
                    current.x + (next.x - current.x) * amount,
                    current.y + (next.y - current.y) * amount,
                    nearPlane,
                    current.u + (next.u - current.u) * amount,
                    current.v + (next.v - current.v) * amount
                });
            }
        }
        return clipped;
    }

    static ScreenVertex project(CameraVertex vertex) {
        constexpr double focalLength = 490.0;
        return {
            screenWidth * 0.5 + vertex.x * focalLength / vertex.z,
            screenHeight * 0.5 - vertex.y * focalLength / vertex.z,
            1.0 / vertex.z,
            vertex.u / vertex.z,
            vertex.v / vertex.z
        };
    }

    void rasterizeTriangle(ScreenVertex a, ScreenVertex b, ScreenVertex c, Block block,
                           int faceIndex, int blockX, int blockY, int blockZ,
                           double lighting, double fog) {
        const double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(area) < 0.00001) return;
        const int minX = std::clamp(static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))), 0, screenWidth - 1);
        const int maxX = std::clamp(static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))), 0, screenWidth - 1);
        const int minY = std::clamp(static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))), 0, screenHeight - 1);
        const int maxY = std::clamp(static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))), 0, screenHeight - 1);

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const double px = x + 0.5;
                const double py = y + 0.5;
                const double wa = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
                const double wb = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
                const double wc = 1.0 - wa - wb;
                if (wa < -0.0001 || wb < -0.0001 || wc < -0.0001) continue;
                const double inverseDepth = wa * a.inverseDepth + wb * b.inverseDepth + wc * c.inverseDepth;
                const std::size_t index = static_cast<std::size_t>(y) * screenWidth + x;
                if (inverseDepth > depthBuffer_[index]) {
                    depthBuffer_[index] = inverseDepth;
                    const double textureU =
                        (wa * a.uOverDepth + wb * b.uOverDepth + wc * c.uOverDepth) / inverseDepth;
                    const double textureV =
                        (wa * a.vOverDepth + wb * b.vOverDepth + wc * c.vOverDepth) / inverseDepth;
                    const int textureX = (static_cast<int>(std::floor(textureU * 8.0)) % 8 + 8) % 8;
                    const int textureY = (static_cast<int>(std::floor(textureV * 8.0)) % 8 + 8) % 8;
                    Color color = multiply(
                        sampleTexture(block, faceIndex, blockX, blockY, blockZ, textureX, textureY),
                        lighting);
                    colorBuffer_[index] = rgb(blend(color, {137, 198, 232}, fog));
                }
            }
        }
    }

    void drawFace(const Face& face, Block block, int x, int y, int z, Vec3 eye) {
        const double centerX = x + 0.5 - eye.x;
        const double centerY = y + 0.5 - eye.y;
        const double centerZ = z + 0.5 - eye.z;
        const double facing = face.normalX * centerX + face.normalY * centerY + face.normalZ * centerZ;
        if (facing >= 0.0) return;

        const int faceIndex = static_cast<int>(&face - faces.data());
        std::array<CameraVertex, 4> transformed{};
        for (std::size_t i = 0; i < face.corners.size(); ++i) {
            const auto& corner = face.corners[i];
            transformed[i] = cameraTransform({
                static_cast<double>(x + corner[0]),
                static_cast<double>(y + corner[1]),
                static_cast<double>(z + corner[2])
            }, eye);
            if (faceIndex < 2) {
                transformed[i].u = corner[2];
                transformed[i].v = corner[1];
            } else if (faceIndex < 4) {
                transformed[i].u = corner[0];
                transformed[i].v = corner[2];
            } else {
                transformed[i].u = corner[0];
                transformed[i].v = corner[1];
            }
        }
        const auto clipped = clipNearPlane(transformed);
        if (clipped.size() < 3) return;

        const double distance = std::hypot(std::hypot(centerX, centerZ), centerY);
        double fog = 0.0;
        if (distance > 20.0) {
            fog = std::clamp((distance - 20.0) / 12.0, 0.0, 0.86);
        }
        const double lighting = faceLighting(face);
        const ScreenVertex first = project(clipped[0]);
        for (std::size_t i = 1; i + 1 < clipped.size(); ++i) {
            rasterizeTriangle(first, project(clipped[i]), project(clipped[i + 1]), block,
                              faceIndex, x, y, z, lighting, fog);
        }
    }

    void drawLine(ScreenVertex start, ScreenVertex end, std::uint32_t color) {
        const int steps = std::max(1, static_cast<int>(std::ceil(
            std::max(std::abs(end.x - start.x), std::abs(end.y - start.y)))));
        for (int step = 0; step <= steps; ++step) {
            const double t = static_cast<double>(step) / steps;
            const int x = static_cast<int>(start.x + (end.x - start.x) * t);
            const int y = static_cast<int>(start.y + (end.y - start.y) * t);
            if (x < 0 || x >= screenWidth || y < 0 || y >= screenHeight) continue;
            const double inverseDepth = start.inverseDepth + (end.inverseDepth - start.inverseDepth) * t;
            const std::size_t index = static_cast<std::size_t>(y) * screenWidth + x;
            if (inverseDepth + 0.002 >= depthBuffer_[index]) colorBuffer_[index] = color;
        }
    }

    void drawSelectionOutline(const Hit& hit, Vec3 eye) {
        constexpr double expansion = 0.003;
        std::array<ScreenVertex, 8> corners{};
        for (int index = 0; index < 8; ++index) {
            const Vec3 vertex{
                hit.x + ((index & 1) ? 1.0 + expansion : -expansion),
                hit.y + ((index & 2) ? 1.0 + expansion : -expansion),
                hit.z + ((index & 4) ? 1.0 + expansion : -expansion)
            };
            const CameraVertex transformed = cameraTransform(vertex, eye);
            if (transformed.z < 0.08) return;
            corners[index] = project(transformed);
        }
        constexpr std::array<std::array<int, 2>, 12> edges{{
            {{0,1}}, {{0,2}}, {{0,4}}, {{1,3}}, {{1,5}}, {{2,3}},
            {{2,6}}, {{3,7}}, {{4,5}}, {{4,6}}, {{5,7}}, {{6,7}}
        }};
        for (const auto& edge : edges) {
            drawLine(corners[edge[0]], corners[edge[1]], 0x24231aU);
        }
    }

    void render() {
        const Color skyTop{85, 163, 223};
        const Color skyBottom{176, 215, 239};
        for (int y = 0; y < screenHeight; ++y) {
            const Color sky = blend(skyTop, skyBottom, static_cast<double>(y) / screenHeight);
            const std::uint32_t packed = rgb(sky);
            std::fill_n(colorBuffer_.begin() + static_cast<std::ptrdiff_t>(y * screenWidth),
                        screenWidth, packed);
        }
        std::fill(depthBuffer_.begin(), depthBuffer_.end(), 0.0);
        const Vec3 eye{player_.x, player_.y + 1.62, player_.z};
        const int minX = std::max(0, static_cast<int>(player_.x) - 25);
        const int maxX = std::min(worldWidth - 1, static_cast<int>(player_.x) + 25);
        const int minZ = std::max(0, static_cast<int>(player_.z) - 25);
        const int maxZ = std::min(worldDepth - 1, static_cast<int>(player_.z) + 25);

        for (int x = minX; x <= maxX; ++x) {
            for (int z = minZ; z <= maxZ; ++z) {
                const double dx = x + 0.5 - player_.x;
                const double dz = z + 0.5 - player_.z;
                if (dx * dx + dz * dz > 26.0 * 26.0) continue;
                for (int y = 0; y < worldHeight; ++y) {
                    const Block block = world_.get(x, y, z);
                    if (!solid(block)) continue;
                    const double dy = y + 0.5 - eye.y;
                    if (dx * dx + dy * dy + dz * dz > 29.0 * 29.0) continue;

                    for (const Face& face : faces) {
                        if (!solid(world_.get(x + face.neighborX, y + face.neighborY, z + face.neighborZ))) {
                            drawFace(face, block, x, y, z, eye);
                        }
                    }
                }
            }
        }

        const auto targeted = raycast(eye, lookDirection(), 6.0);
        if (targeted) drawSelectionOutline(*targeted, eye);
    }

    void setForeground(Color color) {
#ifdef _WIN32
        SetTextColor(deviceContext_, RGB(color.r, color.g, color.b));
#else
        XSetForeground(display_, gc_, (static_cast<unsigned long>(color.r) << 16)
                       | (static_cast<unsigned long>(color.g) << 8)
                       | static_cast<unsigned long>(color.b));
#endif
    }

    void fillRectangle(int x, int y, int width, int height, Color color) {
#ifdef _WIN32
        RECT bounds{x, y, x + width, y + height};
        HBRUSH brush = CreateSolidBrush(RGB(color.r, color.g, color.b));
        FillRect(deviceContext_, &bounds, brush);
        DeleteObject(brush);
#else
        setForeground(color);
        XFillRectangle(display_, window_, gc_, x, y,
                       static_cast<unsigned int>(width), static_cast<unsigned int>(height));
#endif
    }

    void outlineRectangle(int x, int y, int width, int height, Color color) {
#ifdef _WIN32
        RECT bounds{x, y, x + width, y + height};
        HBRUSH brush = CreateSolidBrush(RGB(color.r, color.g, color.b));
        FrameRect(deviceContext_, &bounds, brush);
        DeleteObject(brush);
#else
        setForeground(color);
        XDrawRectangle(display_, window_, gc_, x, y,
                       static_cast<unsigned int>(width), static_cast<unsigned int>(height));
#endif
    }

    void drawText(int x, int y, const std::string& text, Color color) {
        setForeground(color);
#ifdef _WIN32
        SetBkMode(deviceContext_, TRANSPARENT);
        TextOutA(deviceContext_, x, y - 14, text.c_str(), static_cast<int>(text.size()));
#else
        XDrawString(display_, window_, gc_, x, y, text.c_str(), static_cast<int>(text.size()));
#endif
    }

    void present() {
#ifdef _WIN32
        StretchDIBits(deviceContext_, 0, 0, screenWidth, screenHeight, 0, 0,
                      screenWidth, screenHeight, colorBuffer_.data(), &bitmapInfo_,
                      DIB_RGB_COLORS, SRCCOPY);
#else
        if (image_->bits_per_pixel == 32) {
            auto* destination = reinterpret_cast<std::uint32_t*>(image_->data);
            const int stride = image_->bytes_per_line / 4;
            for (int y = 0; y < screenHeight; ++y) {
                const std::size_t row = static_cast<std::size_t>(y) * screenWidth;
                const std::size_t outputRow = static_cast<std::size_t>(y) * stride;
                for (int x = 0; x < screenWidth; ++x) {
                    const std::uint32_t color = colorBuffer_[row + x];
                    destination[outputRow + x] = (static_cast<std::uint32_t>(image_->red_mask & 0xff0000U)
                        & color) | (static_cast<std::uint32_t>(image_->green_mask & 0x00ff00U) & color)
                        | (static_cast<std::uint32_t>(image_->blue_mask & 0x0000ffU) & color);
                }
            }
        } else {
            for (int y = 0; y < screenHeight; ++y) {
                for (int x = 0; x < screenWidth; ++x) {
                    XPutPixel(image_, x, y, colorBuffer_[static_cast<std::size_t>(y) * screenWidth + x]);
                }
            }
        }
        XPutImage(display_, window_, gc_, image_, 0, 0, 0, 0, screenWidth, screenHeight);
#endif

        fillRectangle(screenWidth / 2 - 1, screenHeight / 2 - 8, 2, 16, {23, 31, 35});
        fillRectangle(screenWidth / 2 - 8, screenHeight / 2 - 1, 16, 2, {23, 31, 35});
        outlineRectangle(screenWidth / 2 - 10, screenHeight / 2 - 10, 20, 20, {255, 255, 255});

        const int slotSize = 46;
        const int gap = 4;
        const int barWidth = 9 * slotSize + 8 * gap;
        const int barX = (screenWidth - barWidth) / 2;
        const int barY = screenHeight - 64;
        fillRectangle(barX - 7, barY - 7, barWidth + 14, slotSize + 14, {19, 24, 28});
        for (int slot = 0; slot < 9; ++slot) {
            const int x = barX + slot * (slotSize + gap);
            fillRectangle(x - 2, barY - 2, slotSize + 4, slotSize + 4,
                          slot == selectedSlot_ ? Color{255, 235, 113} : Color{105, 117, 121});
            fillRectangle(x, barY, slotSize, slotSize, {59, 67, 70});
            const Color icon = blockIconColor(hotbarBlocks[slot], 2, slot, 1, 2);
            fillRectangle(x + 11, barY + 9, 24, 24, icon);
            drawText(x + 3, barY + 42, std::to_string(slot + 1), {226, 231, 231});
        }

        if (showHelp_) {
            fillRectangle(15, 15, 331, 105, {25, 34, 39});
            drawText(27, 38, "HYPERVOX  |  Creative voxel sandbox", {244, 246, 232});
            drawText(27, 59, "WASD move   Space jump   Shift sprint", {220, 230, 235});
            drawText(27, 80, "Left click mine   Right click place", {220, 230, 235});
            drawText(27, 101, "1-9 / scroll select   Esc free mouse   F1 hide", {220, 230, 235});
        }

        drawText(18, screenHeight - 22, blockNames[selectedSlot_], {247, 248, 239});
        if (!mouseCaptured_) {
            drawText(screenWidth / 2 - 66, 35, "Click to capture mouse", {255, 255, 255});
        }
#ifdef _WIN32
        GdiFlush();
#else
        XFlush(display_);
#endif
    }
};

} // namespace

int main(int argc, char** argv) {
    try {
        Game game(argc > 0 ? argv[0] : "hypervox");
        if (argc > 1 && std::string(argv[1]) == "--self-test") {
            return game.selfTest() ? 0 : 1;
        }
        return game.run();
    } catch (const std::exception& error) {
        std::cerr << "HyperVox failed: " << error.what() << '\n';
        return 1;
    }
}
