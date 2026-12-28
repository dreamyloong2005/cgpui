// Local, single-threaded x64 test executable only. No dump and no symbol loading.
#include "studio_crash_unwind.hpp"

#if !defined(_M_X64) || defined(_M_ARM64EC)
#error This probe requires native Windows x64 unwinding.
#endif

#include <windows.h>

namespace studio_crash {
namespace {
ULONG64 image_base;
DWORD paint_thread;

char* hex(char* out, DWORD value) noexcept {
  for (int shift = 28; shift >= 0; shift -= 4)
    *out++ = "0123456789abcdef"[(value >> shift) & 15];
  return out;
}

// Work on the exception context, not the stack of the reporting filter.
// RaiseException starts in the OS. Discard its frames and stop at the
// first external caller above our executable. Never guess missing frames.
void report(CONTEXT context, DWORD code) noexcept {
  ULONG_PTR low{}, high{};
  GetCurrentThreadStackLimits(&low, &high);
  constexpr unsigned limit = 32;
  char line[32 + limit * 9] = "code=";
  char* next = hex(line + 5, code);
  for (char ch : " rvas=") if (ch) *next++ = ch;
  unsigned count = 0;
  for (unsigned depth = 0; depth < limit; ++depth) {
    const auto pc = context.Rip;
    const auto sp = context.Rsp;
    if (!pc || sp < low || sp >= high) return;
    ULONG64 base{};
    auto* entry = RtlLookupFunctionEntry(pc, &base, nullptr);
    if (count && base != image_base) {
      if (!entry || count < 4) return;
      *next++ = '\n';
      DWORD written{};
      WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, static_cast<DWORD>(next - line), &written, nullptr);
      return;
    }
    if (!entry || pc < base || pc - base < entry->BeginAddress || pc - base >= entry->EndAddress)
      return;
    if (base == image_base) {
      if (!depth) return; // Only return PCs are reported, never the initial fault PC.
      if (count++) *next++ = ',';
      next = hex(next, static_cast<DWORD>(pc - base));
    }
    void* data{};
    ULONG64 frame{};
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, pc, entry, &context, &data, &frame, nullptr);
    if (context.Rsp <= sp) return;
  }
}

LONG WINAPI on_exception(EXCEPTION_POINTERS* fault) noexcept {
  if (!fault || !fault->ContextRecord || !fault->ExceptionRecord ||
      GetCurrentThreadId() != paint_thread || fault->ExceptionRecord->ExceptionCode != probe_exception_code ||
      !(fault->ExceptionRecord->ExceptionFlags & EXCEPTION_NONCONTINUABLE) ||
      fault->ExceptionRecord->NumberParameters != 0)
    return EXCEPTION_CONTINUE_SEARCH;
  report(*fault->ContextRecord, fault->ExceptionRecord->ExceptionCode);
  return EXCEPTION_EXECUTE_HANDLER;
}
} // namespace

bool install_filter() noexcept {
  image_base = reinterpret_cast<ULONG64>(GetModuleHandleW(nullptr));
  paint_thread = GetCurrentThreadId();
  if (!image_base || !paint_thread) return false;
  SetUnhandledExceptionFilter(on_exception);
  return true;
}
} // namespace studio_crash
