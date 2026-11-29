#pragma once

#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <string>
#include <unordered_map>

namespace dfps {

// Construct and destroy on the same COM-initialized thread.
class SessionVolume {
public:
    SessionVolume();
    ~SessionVolume();
    void apply(int percent);

private:
    struct Change {
        Microsoft::WRL::ComPtr<ISimpleAudioVolume> session;
        float original;
        float applied;
        int restoreFailures = 0;
    };

    void updateSessions(IMMDevice& device, float multiplier);
    void restore();

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> mDevices;
    std::unordered_map<std::wstring, Change> mChanges;
};

} // namespace dfps
