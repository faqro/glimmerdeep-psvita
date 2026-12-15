#include "core/audio.hpp"
#include "core/input.hpp"
#include "core/save.hpp"
#include "gfx/renderer.hpp"
#include "net/net.hpp"
#include "scenes/scene_manager.hpp"
#include "wiistero/wiistero.hpp"
#include <cstdlib>
#include <psp2/kernel/processmgr.h>

// newlib's default heap is small: the game keeps the decoded atlas, the CA bundle copy and the WebRTC stack here
extern "C" unsigned int _newlib_heap_size_user = 160u * 1024u * 1024u;
// The default 256 KiB main-thread stack overflows in the 6x6 room-grid generators
extern "C" unsigned int sceUserMainThreadStackSize = 2u * 1024u * 1024u;

namespace {
constexpr float FRAME_MS = 1000.0f / 60.0f;
}

int main() {
    g_save.init();
    g_gfx.init();
    g_input.init();
    g_audio.init();

    uint64_t t0 = sceKernelGetProcessTimeWide();
    std::srand(static_cast<unsigned int>(t0 ^ (t0 >> 32)));
    {
        uint32_t seedEnt[2] = { static_cast<uint32_t>(t0), static_cast<uint32_t>(t0 >> 32) };
        wiistero::addEntropy(reinterpret_cast<const uint8_t*>(seedEnt), sizeof(seedEnt));
    }

    g_scenes.goMenu();

    uint64_t lastTick = sceKernelGetProcessTimeWide();
    while (!g_scenes.wantsExit()) {
        uint64_t now = sceKernelGetProcessTimeWide();
        float deltaMs = static_cast<float>(now - lastTick) / 1000.0f;
        lastTick = now;
        if (deltaMs < 1.0f) deltaMs = FRAME_MS;
        if (deltaMs > 33.4f) deltaMs = 33.4f; // keeps per-frame movement small enough for wall collision

        g_input.poll(deltaMs);

        // Feed controller + timer jitter into Wiistero CSPRNG
        uint32_t jitter[2] = { static_cast<uint32_t>(now), g_input.rawJitter() };
        wiistero::addEntropy(reinterpret_cast<const uint8_t*>(jitter), sizeof(jitter));

        // Renderer::endFrame() waits for the vertical blank, which paces the loop at 60 fps
        g_scenes.updateAndRender(deltaMs);
    }

    g_net.shutdown();
    g_audio.shutdown();
    g_gfx.shutdown();
    g_input.shutdown();
    sceKernelExitProcess(0);
    return 0;
}
