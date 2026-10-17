#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cstdio>

// Test DLL only, built in its own directory so it cannot replace an app's SDK.
// Reject overlapping Wait/Abort calls and emulate DMA completion/leased buffers.
// No vendor library is loaded and no physical device is accessed.
namespace {
std::atomic<bool> waiting{false};
std::atomic<bool> complete_buffers{false};
std::atomic<unsigned long> wait_count{0}, abort_overlaps{0}, max_wait_ms{0}, frees{0};
}
#define API extern "C" __declspec(dllexport)
API void WINAPI FmcwTestCompleteBuffers(int enabled) { complete_buffers.store(enabled != 0); }
API unsigned long WINAPI FmcwTestWaitCount() { return wait_count.load(); }
API unsigned long WINAPI FmcwTestAbortOverlaps() { return abort_overlaps.load(); }
API unsigned long WINAPI FmcwTestMaxWaitMs() { return max_wait_ms.load(); }
API unsigned long WINAPI FmcwTestFreeCount() { return frees.load(); }
API HANDLE WINAPI AlazarGetBoardBySystemID(unsigned long, unsigned long) { return reinterpret_cast<HANDLE>(1); }
API unsigned long WINAPI AlazarGetBoardKind(HANDLE) { return 33; }
API unsigned long WINAPI AlazarSetCaptureClock(HANDLE, unsigned long, unsigned long, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarInputControlEx(HANDLE, unsigned char, unsigned long, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarSetTriggerOperation(HANDLE, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarSetExternalTrigger(HANDLE, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarSetTriggerDelay(HANDLE, unsigned long) { return 512; }
API unsigned long WINAPI AlazarSetTriggerTimeOut(HANDLE, unsigned long) { return 512; }
API unsigned long WINAPI AlazarConfigureAuxIO(HANDLE, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarGetChannelInfo(HANDLE, unsigned long* max_samples, unsigned char* bits) { *max_samples = 1024 * 1024; *bits = 12; return 512; }
API unsigned short* WINAPI AlazarAllocBufferU16(HANDLE, unsigned long bytes) { return static_cast<unsigned short*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)); }
API unsigned long WINAPI AlazarFreeBufferU16(HANDLE, unsigned short* data) { VirtualFree(data, 0, MEM_RELEASE); ++frees; return 512; }
API unsigned long WINAPI AlazarSetRecordSize(HANDLE, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarBeforeAsyncRead(HANDLE, unsigned long, long, unsigned long, unsigned long, unsigned long, unsigned long) { return 512; }
API unsigned long WINAPI AlazarPostAsyncBuffer(HANDLE, void*, unsigned long) { return 512; }
API unsigned long WINAPI AlazarStartCapture(HANDLE) { return 512; }
API unsigned long WINAPI AlazarWaitAsyncBufferComplete(HANDLE, void*, unsigned long timeout_ms) {
  waiting.store(true);
  ++wait_count;
  if (timeout_ms > max_wait_ms.load()) max_wait_ms.store(timeout_ms);
  if (!complete_buffers.load()) Sleep(timeout_ms);
  waiting.store(false);
  return complete_buffers.load() ? 512 : 579; // ApiSuccess / ApiWaitTimeout
}
API unsigned long WINAPI AlazarAbortAsyncRead(HANDLE) {
  const bool overlaps = waiting.load();
  if (overlaps) ++abort_overlaps;
  return overlaps ? 513 : 512;
}
API const char* WINAPI AlazarErrorToText(unsigned long) { return "Fake SDK detected Abort/Wait overlap"; }
