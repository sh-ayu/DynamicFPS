#include "mod/SessionVolume.hpp"

#include <cmath>
#include <memory>

namespace dfps {
using Microsoft::WRL::ComPtr;

SessionVolume::SessionVolume() {
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mDevices));
}

SessionVolume::~SessionVolume() { restore(); }

void SessionVolume::restore() {
    constexpr int kMaxRestoreFailures = 3;
    for (auto it = mChanges.begin(); it != mChanges.end();) {
        auto& change = it->second;
        float current = 0;
        if (FAILED(change.session->GetMasterVolume(&current))) {
            if (++change.restoreFailures >= kMaxRestoreFailures) {
                it = mChanges.erase(it);
            } else {
                ++it;
            }
            continue;
        }
        if (std::abs(current - change.applied) > 0.0001f ||
            SUCCEEDED(change.session->SetMasterVolume(change.original, nullptr))) {
            it = mChanges.erase(it);
        } else if (++change.restoreFailures >= kMaxRestoreFailures) {
            it = mChanges.erase(it);
        } else {
            ++it;
        }
    }
}

void SessionVolume::apply(int percent) {
    if (percent == 100) {
        restore();
        return;
    }
    ComPtr<IMMDeviceCollection> devices;
    UINT count = 0;
    if (!mDevices || FAILED(mDevices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices)) ||
        FAILED(devices->GetCount(&count))) return;

    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (SUCCEEDED(devices->Item(i, &device))) updateSessions(*device.Get(), percent / 100.0f);
    }
}

void SessionVolume::updateSessions(IMMDevice& device, float multiplier) {
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    int count = 0;
    if (FAILED(device.Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                               reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(&sessions)) || FAILED(sessions->GetCount(&count))) return;

    for (int i = 0; i < count; ++i) {
        ComPtr<IAudioSessionControl> control;
        ComPtr<IAudioSessionControl2> control2;
        ComPtr<ISimpleAudioVolume> volume;
        DWORD pid = 0;
        if (FAILED(sessions->GetSession(i, &control)) || FAILED(control.As(&control2)) ||
            control2->GetProcessId(&pid) != S_OK || pid != GetCurrentProcessId() ||
            FAILED(control.As(&volume))) continue;

        LPWSTR rawId = nullptr;
        if (FAILED(control2->GetSessionInstanceIdentifier(&rawId)) || !rawId) continue;
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> id(rawId, &CoTaskMemFree);

        float current = 0;
        if (FAILED(volume->GetMasterVolume(&current))) continue;
        auto [it, inserted] = mChanges.try_emplace(id.get(), Change{volume, current, current});
        auto& change = it->second;
        change.session = volume;
        change.restoreFailures = 0;
        // A mixer adjustment while reduced becomes the new normal volume.
        if (std::abs(current - change.applied) > 0.0001f) {
            change.original = current;
            change.applied = current;
        }
        float const target = change.original * multiplier;
        if (std::abs(current - target) > 0.0001f && SUCCEEDED(volume->SetMasterVolume(target, nullptr))) {
            change.applied = target;
        }
    }
}

} // namespace dfps
