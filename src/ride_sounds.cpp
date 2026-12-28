#include "ride_sounds.h"

#include <windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <atomic>
#include <format>

#include "core/log.h"
#include "core/tone.h"

namespace {
constexpr int kRate = 48000;

struct Failure : IXAudio2EngineCallback {
  std::atomic<bool> happened{false};
  STDMETHOD_(void, OnProcessingPassStart)() override {}
  STDMETHOD_(void, OnProcessingPassEnd)() override {}
  STDMETHOD_(void, OnCriticalError)(HRESULT) override { happened = true; }  // the device is gone
};
}  // namespace

struct RideSounds::Device {
  Failure failure;
  IXAudio2* engine = nullptr;
  IXAudio2MasteringVoice* out = nullptr;
  IXAudio2SourceVoice *reach = nullptr, *edge = nullptr, *wood = nullptr, *metal = nullptr;
  std::vector<int16_t> reach_wave = reach_tone(kRate), edge_wave = edge_tone(kRate), wood_wave = wood_pulse(kRate), metal_wave = metal_pulse(kRate);

  bool open() {
    // A part of Windows since version 10.
    const HMODULE dll = LoadLibraryExW(L"xaudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto create = dll ? reinterpret_cast<HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR)>(GetProcAddress(dll, "XAudio2Create")) : nullptr;
    HRESULT r = create ? create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR) : E_NOTIMPL;
    if (SUCCEEDED(r)) r = engine->RegisterForCallbacks(&failure);
    // Always two channels: Windows spreads them over whatever speakers there are.
    if (SUCCEEDED(r)) r = engine->CreateMasteringVoice(&out, 2, kRate, 0, nullptr, nullptr, AudioCategory_GameEffects);
    if (SUCCEEDED(r)) r = loop(reach, reach_wave);
    if (SUCCEEDED(r)) r = loop(edge, edge_wave);
    for (auto* voice : {&wood, &metal})
      if (SUCCEEDED(r)) r = single(*voice);
    if (FAILED(r)) log_line(std::format("no sound device for the road: {:x}", static_cast<unsigned>(r)));
    return SUCCEEDED(r);
  }

  HRESULT loop(IXAudio2SourceVoice*& voice, const std::vector<int16_t>& wave) {
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, kRate, kRate * 4, 4, 16, 0};
    HRESULT r = engine->CreateSourceVoice(&voice, &format);
    if (FAILED(r)) return r;
    voice->SetVolume(0);
    const XAUDIO2_BUFFER buffer{.AudioBytes = static_cast<UINT32>(wave.size() * 2), .pAudioData = reinterpret_cast<const BYTE*>(wave.data()), .LoopCount = XAUDIO2_LOOP_INFINITE};
    r = voice->SubmitSourceBuffer(&buffer);
    return SUCCEEDED(r) ? voice->Start() : r;
  }

  HRESULT single(IXAudio2SourceVoice*& voice) {
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, kRate, kRate * 2, 2, 16, 0};
    const HRESULT r = engine->CreateSourceVoice(&voice, &format);
    return SUCCEEDED(r) ? voice->Start() : r;
  }

  void strike(IXAudio2SourceVoice* voice, const std::vector<int16_t>& wave, const Pulse& p) {
    const float sides[] = {p.left, p.right};
    voice->SetOutputMatrix(out, 1, 2, sides);
    voice->SetFrequencyRatio(p.pitch);
    const XAUDIO2_BUFFER buffer{.Flags = XAUDIO2_END_OF_STREAM, .AudioBytes = static_cast<UINT32>(wave.size() * 2), .pAudioData = reinterpret_cast<const BYTE*>(wave.data())};
    voice->SubmitSourceBuffer(&buffer);
  }

  ~Device() {
    for (auto* voice : {reach, edge, wood, metal})
      if (voice) voice->DestroyVoice();
    if (out) out->DestroyVoice();
    if (engine) engine->Release();
  }
};

RideSounds::RideSounds() = default;
RideSounds::~RideSounds() { delete device_; }

float RideSounds::volume(int loudness) {
  constexpr float volumes[] = {0, 0.12f, 0.3f, 0.75f};
  return volumes[std::clamp(loudness, 0, 3)];
}

bool RideSounds::ready(bool wanted) {
  const auto now = GetTickCount64();
  if (device_ && device_->failure.happened) delete std::exchange(device_, nullptr);
  if (device_ || !wanted || now < try_again_) return device_ != nullptr;
  device_ = new Device;
  if (!device_->open()) {
    delete std::exchange(device_, nullptr);
    try_again_ = now + 5000;
    return false;
  }
  now_ = {};
  last_ = now;
  return true;
}

bool RideSounds::set_pulses(const std::optional<Pulse>& wood, const std::optional<Pulse>& metal) {
  const auto heard = [](const std::optional<Pulse>& p) { return p && (p->left || p->right); };
  const bool wanted = heard(wood) || heard(metal);
  if (!ready(wanted)) return !wanted;
  const auto now = static_cast<int64_t>(GetTickCount64());
  if (wood_clock_.due(heard(wood) ? wood : std::nullopt, now)) device_->strike(device_->wood, device_->wood_wave, *wood);
  if (metal_clock_.due(heard(metal) ? metal : std::nullopt, now)) device_->strike(device_->metal, device_->metal_wave, *metal);
  return true;
}

bool RideSounds::set(bool reach, const EdgeCue& edge, int loudness) {
  const RoadMix want = road_mix(reach, edge, volume(loudness));
  if (!ready(!want.silent())) return want.silent();
  const auto now = GetTickCount64();
  const int elapsed = static_cast<int>(std::min<unsigned long long>(now - last_, 20));
  last_ = now;
  const RoadMix next = faded(now_, want, elapsed);
  if (next == now_) return true;
  now_ = next;
  const float sides[] = {now_.left, 0, 0, now_.right};
  device_->reach->SetVolume(now_.reach);
  device_->edge->SetOutputMatrix(device_->out, 2, 2, sides);
  device_->edge->SetVolume(1);
  device_->edge->SetFrequencyRatio(now_.pitch);
  return true;
}
