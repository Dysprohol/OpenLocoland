// The one small interface between our own DirectDraw / Direct3D 7 objects (draw_ddraw.cpp, draw_device.cpp) and the
// graphics API that really draws (draw_d3d11.cpp, Direct3D 11). The objects keep every surface's picture in memory
// in the surface's own format and decide what happens; the backend only holds pictures on the graphics card,
// copies, fills, draws triangles and shows the result, so another backend could take its place.
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

namespace drawl {

// A picture on the graphics card: a colour image (8 bits a channel, a render target too) or a 16-bit depth image.
struct GpuImage;

// A vertex as Direct3D 7 gives the engine's pre-transformed ones: x, y in pixels, z, 1/w, two colours (D3DCOLOR,
// 0xAARRGGBB) and a texture coordinate.
struct Vertex {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};

enum class Topology { Points, Lines, LineStrip, Triangles, TriangleStrip };

// The states of a draw, with Direct3D 7's own values (D3DBLEND, D3DCMPFUNC, D3DCULL, D3DTEXTUREFILTER,
// D3DTEXTUREADDRESS, D3DTEXTUREOP, D3DTA_...).
struct Pipeline {
    bool blend = false;
    uint8_t src_blend = 2, dest_blend = 1;   // ONE, ZERO
    bool z_enable = false, z_write = true;
    uint8_t z_func = 4;                       // LESSEQUAL
    uint8_t cull = 3;                         // CCW
    uint8_t mag_filter = 1, min_filter = 1;   // POINT
    uint8_t address_u = 1, address_v = 1;     // WRAP
    bool texture = false;
    // stages 0-3: the operation and its two arguments (stage 0's defaults: MODULATE / SELECTARG1 of TEXTURE and CURRENT;
    // the others DISABLE)
    int colour_op[4][3] = {{4, 2, 1}, {1, 2, 1}, {1, 2, 1}, {1, 2, 1}};
    int alpha_op[4][3] = {{2, 2, 1}, {1, 2, 1}, {1, 2, 1}, {1, 2, 1}};
    bool specular = false;
    uint32_t factor = 0xFFFFFFFF;
    bool fog = false;
    uint32_t fog_colour = 0;
    bool alpha_test = false;
    uint8_t alpha_func = 8, alpha_ref = 0;    // ALWAYS
};

enum class CopyMode {
    Plain,   // the source as it is
    Key,     // the source's pixels of a 16-bit colour key left out
    Cut,     // each colour cut to 16 bits (a copy into a 16-bit surface)
};

class Backend {
public:
    virtual ~Backend() = default;
    // "hardware: <adapter> (feature level ...)" or "WARP (software)"
    virtual const std::string& device_name() const = 0;
    virtual bool software() const = 0;

    virtual GpuImage* make_colour(int w, int h) = 0;
    virtual GpuImage* make_depth(int w, int h) = 0;
    virtual void free(GpuImage* image) = 0;

    // Colours as 0xAABBGGRR words (R8G8B8A8 in memory), `pitch` in bytes.
    virtual void upload(GpuImage* image, const RECT& rect, const uint32_t* rgba, int pitch) = 0;
    virtual void read(GpuImage* image, const RECT& rect, uint32_t* rgba, int pitch) = 0;
    // The same cut to 16 bits on the card (R5G6B5, or X1R5G5B5 for !r565): 16-bit values, `pitch` in bytes.
    virtual void read16(GpuImage* image, const RECT& rect, uint16_t* pixels, int pitch, bool r565) = 0;
    // 16-bit depth values: written as they are into a depth image, read back from one.
    virtual void upload_depth(GpuImage* depth, const RECT& rect, const uint16_t* values, int pitch) = 0;
    virtual bool read_depth(GpuImage* depth, const RECT& rect, uint16_t* values, int pitch) = 0;

    virtual void fill(GpuImage* image, const RECT& rect, uint32_t rgba) = 0;
    virtual void fill_depth(GpuImage* depth, const RECT& rect, float z) = 0;
    // A rectangle of `src` onto a rectangle of `dst` (stretched by nearest pixel, or filtered with `linear`); `key` is
    // the 16-bit colour of CopyMode::Key, `r565` the 16-bit format of the key and the cut.
    virtual void copy(GpuImage* dst, const RECT& dst_rect, GpuImage* src, const RECT& src_rect, CopyMode mode, uint32_t key,
                      bool r565, bool linear = false) = 0;
    // The write-back of a lock: `pixels` (rows of rect's width) is the 16-bit picture of `rect` the CPU has now; where it
    // differs from the image cut to 16 bits, the 2 x 2 block with the pixel at its bottom right takes its colour, widened by
    // repeating the top bits (the card works out the blocks).
    virtual void write_back(GpuImage* image, const RECT& rect, const uint16_t* pixels, bool r565) = 0;

    // Triangles or lines into `target` (and `depth`, which may be null), clipped to `viewport`.
    virtual void draw(GpuImage* target, GpuImage* depth, const RECT& viewport, const Pipeline& state, GpuImage* texture,
                      Topology topology, const Vertex* vertices, int count) = 0;

    // A rectangle of `image` shown in `window`'s client area at `dst` (stretched as asked), the rest black.
    virtual bool present(HWND window, GpuImage* image, const RECT& src, const RECT& dst, bool linear) = 0;

    // A device lost (removed or reset by the driver, the card taken out, a driver update) is made again at the next
    // present, every picture with it - the GpuImage pointers stay, their pictures are black (a depth image 0). The
    // number goes up each time, so the objects upload their copies in memory again.
    virtual unsigned generation() const = 0;
    // Test mode (c40092): the next present takes the device as lost, so the path above runs on a sound card.
    virtual void simulate_device_lost() = 0;
    // Test mode (c40093): the next present keeps a copy of the window's picture as it is shown (stretched, bars
    // included; 0xAABBGGRR), taken once by take_window_picture.
    virtual void capture_next_present() = 0;
    virtual bool take_window_picture(std::vector<uint32_t>& rgba, int& w, int& h) = 0;
};

// The Direct3D 11 backend: a graphics card at feature level 10.0 or better, else WARP; nullptr when neither works
// (`why` says what failed). `force_warp`: the software device even where a card is there (tests).
Backend* make_d3d11_backend(bool force_warp, std::string& why);

}  // namespace drawl
