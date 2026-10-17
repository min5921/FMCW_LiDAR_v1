#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "drivers/alazar/alazar_digitizer.h"
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace {
int failures = 0;
void expect(bool condition, const char* message) {
  if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
using Counter = unsigned long (WINAPI*)();
using CompleteBuffers = void (WINAPI*)(int);
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  // ATSApi is delay loaded. Preload only our isolated test DLL before any board
  // API, otherwise loading the real vendor SDK would reset physical boards.
  const auto stub = LoadLibraryA(argv[1]);
  if (!stub) return 3;
  const auto complete = reinterpret_cast<CompleteBuffers>(GetProcAddress(stub, "FmcwTestCompleteBuffers"));
  const auto waits = reinterpret_cast<Counter>(GetProcAddress(stub, "FmcwTestWaitCount"));
  const auto overlaps = reinterpret_cast<Counter>(GetProcAddress(stub, "FmcwTestAbortOverlaps"));
  const auto max_wait = reinterpret_cast<Counter>(GetProcAddress(stub, "FmcwTestMaxWaitMs"));
  const auto frees = reinterpret_cast<Counter>(GetProcAddress(stub, "FmcwTestFreeCount"));
  if (!complete || !waits || !overlaps || !max_wait || !frees || GetModuleHandleA("ATSApi.dll") != stub) return 4;

  using Clock = std::chrono::steady_clock;
  using namespace std::chrono_literals;
  fmcw::SystemConfig config;
  config.runtime.acquisition_source = fmcw::AcquisitionSource::Alazar;
  config.digitizer.dma_buffer_count = 2;
  fmcw::AlazarDigitizer adc;
  std::string error;
  if (!adc.configure(config, error) || !adc.connect(error) || !adc.start(error)) {
    std::cerr << error << '\n'; return 5;
  }

  fmcw::FrameWaitResult result = fmcw::FrameWaitResult::Error;
  std::thread receiver([&] {
    fmcw::MutableRawFrameBatchPtr batch;
    std::string wait_error;
    result = adc.waitForBatch(batch, 5s, wait_error);
  });
  const auto entered_deadline = Clock::now() + 1s;
  while (waits() == 0 && Clock::now() < entered_deadline) Sleep(1);
  expect(waits() > 0, "receiver entered the SDK wait");
  auto begin = Clock::now();
  expect(adc.abort(error), "abort succeeds with an SDK wait in flight");
  receiver.join();
  expect(Clock::now() - begin < 500ms, "a 5 second caller timeout does not delay Stop");
  expect(result == fmcw::FrameWaitResult::Stopped, "cancelled receiver returns Stopped");
  expect(overlaps() == 0, "Abort never overlaps an SDK Wait");
  expect(max_wait() <= 50, "each SDK wait is at most 50 milliseconds");
  expect(adc.stop(error), "stop releases the aborted ring");

  // Exercise Stop while processing/storage own every DMA buffer. These leases
  // must stay valid until their consumers release them, even after adc.stop().
  expect(adc.start(error), "restart clears the abort flag");
  complete(1);
  const auto free_baseline = frees();
  std::vector<fmcw::MutableRawFrameBatchPtr> held;
  for (unsigned i = 0; i < config.digitizer.dma_buffer_count; ++i) {
    fmcw::MutableRawFrameBatchPtr batch;
    expect(adc.waitForBatch(batch, 0ms, error) == fmcw::FrameWaitResult::FrameReady,
           "test DMA completion yields a leased batch");
    held.push_back(std::move(batch));
  }
  complete(0);
  std::atomic<bool> entering{false};
  receiver = std::thread([&] {
    fmcw::MutableRawFrameBatchPtr batch;
    std::string wait_error;
    entering.store(true);
    result = adc.waitForBatch(batch, 5s, wait_error);
  });
  while (!entering.load()) Sleep(1);
  Sleep(20);
  begin = Clock::now();
  expect(adc.abort(error), "abort wakes a receiver waiting for a DMA lease");
  receiver.join();
  expect(Clock::now() - begin < 500ms, "lease wait releases the device lock for Stop");
  expect(result == fmcw::FrameWaitResult::Stopped, "lease-wait cancellation returns Stopped");
  expect(adc.stop(error), "stop succeeds with outstanding consumer leases");
  expect(frees() == free_baseline, "Stop preserves leased sample memory");
  held.clear();
  expect(frees() == free_baseline + config.digitizer.dma_buffer_count,
         "last consumer frees every retained DMA buffer");

  expect(adc.start(error), "restart after leased Stop succeeds");
  fmcw::MutableRawFrameBatchPtr batch;
  begin = Clock::now();
  expect(adc.waitForBatch(batch, 120ms, error) == fmcw::FrameWaitResult::Timeout,
         "uncancelled wait still times out normally");
  expect(Clock::now() - begin >= 100ms, "wait slices preserve the caller's overall timeout");
  expect(adc.stop(error), "final Stop succeeds");
  expect(overlaps() == 0 && max_wait() <= 50, "all cycles retain SDK serialization");
  std::cout << "Alazar shutdown ordering: " << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}
