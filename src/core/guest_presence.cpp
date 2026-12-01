#include <rex/kernel/guest_presence.h>

#include <atomic>

namespace rex::kernel::guest_presence {
namespace {

// Not 0 before the title has set the context: 0 means "frontend/loading" to
// consumers, and the native renderer evaluates it from its first frame. When
// that frame ran before the title's boot-time XUserSetContext(0x8001, 7),
// the renderer entered its loading-screen state at 0 and flipped on 7 mid
// intro movie, stalling boot on the first frame. An unset value compares like
// the boot value 7 (!= 0 and != 1).
constexpr uint32_t kContextUnset = 0xFFFFFFFFu;
std::atomic<uint32_t> g_gameplay_context_value{kContextUnset};

}  // namespace

void NotifyContext(uint32_t user_index, uint32_t context_id, uint32_t value) {
  constexpr uint32_t kGameplayContext = 0x8001;
  if (user_index != 0 || context_id != kGameplayContext) {
    return;
  }
  g_gameplay_context_value.store(value, std::memory_order_relaxed);
}

uint32_t GameplayContextValue() {
  return g_gameplay_context_value.load(std::memory_order_relaxed);
}

}  // namespace rex::kernel::guest_presence
