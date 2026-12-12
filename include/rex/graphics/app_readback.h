#pragma once

#include <cstdint>

namespace rex::graphics {

// App-registered resolve readback ranges. A native renderer that draws a guest texture the game fills with
// render-to-texture resolves (Skate 3's crowd impostor atlas: the crowd characters are rendered into it
// every frame, then drawn as billboards) needs the resolved pixels in guest memory, where its decoder
// reads them; resolves otherwise stay GPU-side (readback_resolve = none). A resolve that writes into a
// registered range is copied back, like the targeted Import-Skater copy, but only in one GPU frame out of
// native_render_app_readback_frames, and only the first resolve into the range in that frame (the game may
// reuse the memory later in the frame). Vulkan delivers the copy once its submission completes (at a
// later swap); D3D12 waits for it. Slots 0..kAppResolveReadbackSlots-1; length 0 clears
// a slot.
inline constexpr uint32_t kAppResolveReadbackSlots = 4;
void SetAppResolveReadbackRange(uint32_t slot, uint32_t start, uint32_t length);
// Backends: true when this resolve (guest physical start, length) falls in a registered range and the
// range's copy window for this GPU frame is open (opens the window when due).
bool AppResolveReadbackWanted(uint32_t written_address, uint32_t written_length, uint64_t frame);
// Backends, before a resolve: true when the copy destination (RB_COPY_DEST_BASE, guest physical) lies in a
// registered range. Such a resolve must take the readback path even in gameplay, where resolves otherwise
// go GPU-side only.
bool AppResolveReadbackRangeContains(uint32_t copy_dest_base);
// Backends: after a CPU copy has landed in guest memory (any readback path; only copies whose start lies
// in a registered range count).
void NoteAppResolveReadbackCopy(uint32_t written_address);
// The same for a copy delivered after its frame (asynchronous readback): guest_frame = GuestSwapsExecuted()
// when the copy was recorded.
void NoteAppResolveReadbackCopy(uint32_t written_address, uint32_t guest_frame);
// Consumers (a native decoder): the number of CPU copies that have landed in the registered range holding
// this guest physical address, counting on across range changes (0 = not in a range, or no copy yet). A
// new count means the range's guest memory holds a new image (content probes on a few sample points can
// sit on empty background and miss it).
uint32_t AppResolveReadbackCopyCount(uint32_t guest_address);
// Both at once: (guest frame of the latest copy << 32) | copy count, 0 when none. The guest frame is
// GuestSwapsExecuted() when the copy landed: the frame whose commands produced that image.
uint64_t AppResolveReadbackCopyInfo(uint32_t guest_address);

// Guest frame serials. VdSwap numbers the swap packets it writes (NoteGuestSwapIssued returns 1, 2, ..;
// the serial is the packet's fifth word) and the command processor records each serial as it executes the
// packet (NoteGuestSwapExecuted). Guest frame k = the commands issued after the k-th VdSwap: on the
// game's render thread during that frame GuestSwapsIssued() == k, and on the command processor while it
// executes those commands GuestSwapsExecuted() == k. This pairs GPU-side events (a readback copy) with
// what the game's render thread captured for the same frame (Skate 3's crowd impostor quads, whose
// framing changes with each atlas image).
uint32_t NoteGuestSwapIssued();
void NoteGuestSwapExecuted(uint32_t serial);
uint32_t GuestSwapsIssued();
uint32_t GuestSwapsExecuted();

// App readback passes. Under native draw suppression a pass whose surface pitch is suppressed never
// draws, and its resolves are dropped, so nothing reaches a registered range (Skate 3's crowd target
// render draws into a framebuffer-wide surface). A suppressed pass (census key: pitch, MSAA, color 0
// format, EDRAM base) whose resolve destination lies in a registered range is learned and then runs on
// the emulated GPU, draws and resolves, until it stops resolving there (120 frames). A learned pass
// that draws more than 256 times in one frame shares its key with a scene pass: suppressed again
// (logged). Backends, command processor thread only:
// at a suppressed resolve: true to execute it (a learned pass), false to drop it (not an app pass, or
// learned just now: this frame's draws were skipped, its EDRAM holds no image yet);
bool AppReadbackPassResolve(uint64_t pass_key, uint32_t copy_dest_base, uint64_t frame);
// at a suppressed draw: true to execute it (the pass is learned and live).
bool AppReadbackPassDraw(uint64_t pass_key, uint64_t frame);

}  // namespace rex::graphics
