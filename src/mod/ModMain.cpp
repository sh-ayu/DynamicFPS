#include "core/Commands.hpp"
#include "core/PowerState.hpp"
#include "mod/SessionVolume.hpp"
#include "mod/WindowState.hpp"

#include <ll/api/memory/Hook.h>
#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/service/TargetedBedrock.h>
#include <mc/client/game/ClientInstance.h>
#include <mc/client/game/MinecraftGame.h>
#include <mc/client/gui/GuiData.h>
#include <mc/network/LoopbackPacketSender.h>
#include <mc/network/packet/CommandRequestPacket.h>
#include <mc/network/packet/TextPacket.h>
#include <nlohmann/json.hpp>

#include <climits>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

namespace dfps {

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Profile, fpsLimit, volumePercent)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(IdleConfig, enabled, timeoutSeconds, profile)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ConfigData, version, enabled, toggleKey, fullSpeedWhileLoading,
                                  showToggleMessages, focused, hovered, unfocused, minimized, idle)

namespace {
using namespace std::chrono_literals;
using Json = nlohmann::json;

void requireConfigTypes(Json const& value, Json const& defaults) {
    if (defaults.is_object()) {
        if (!value.is_object()) throw std::runtime_error("expected a JSON object");
        for (auto const& [key, field] : defaults.items()) {
            if (auto it = value.find(key); it != value.end()) requireConfigTypes(*it, field);
        }
    } else if (defaults.is_number_integer()) {
        bool fits = false;
        if (value.is_number_unsigned()) {
            fits = value.get<Json::number_unsigned_t>() <= INT_MAX;
        } else if (value.is_number_integer()) {
            auto const number = value.get<Json::number_integer_t>();
            fits = number >= INT_MIN && number <= INT_MAX;
        }
        if (!fits) {
            throw std::runtime_error("expected a 32-bit integer");
        }
    } else if (value.type() != defaults.type()) {
        throw std::runtime_error("unexpected JSON field type");
    }
}

void sendLocalMessage(std::string const& message) {
    if (auto client = ll::service::getClientInstance()) {
        client->getGuiData()->displayClientMessage("[DynamicFPS] " + message, std::nullopt, false);
    }
}

class Mod {
public:
    bool load();
    bool enable();
    bool disable();

    void afterUpdate(MinecraftGame const& game);
    bool handlePacket(Packet const& packet);
    void logError(char const* action, std::exception const& error) const {
        mSelf->getLogger().error("{}: {}", action, error.what());
    }

private:
    bool reload(bool force);
    void watch(std::stop_token stop);
    bool toggleLocked();
    void applyObservationLocked(WindowObservation const& obs);

    std::shared_ptr<ll::mod::NativeMod> mSelf;
    std::filesystem::path mConfigPath;
    std::optional<std::string> mLastConfig;
    bool mLastConfigValid = false;
    std::mutex mMutex;
    std::condition_variable mFrameWake;
    std::condition_variable_any mWorkerWake;
    ConfigData mConfig;
    WindowObservation mObservation;
    PowerState mState = PowerState::Disabled;
    Profile mProfile;
    std::optional<bool> mEnabledOverride;
    bool mToggleMessagePending = false;
    bool mReloadRequested = false;
    std::optional<bool> mReloadResult;
    bool mRunning = false;
    FramePacer mPacer;
    std::jthread mWorker;
};

Mod mod;

LL_TYPE_INSTANCE_HOOK(FrameHook, ll::memory::HookPriority::Normal, MinecraftGame, &MinecraftGame::$update, void) {
    origin();
    try {
        mod.afterUpdate(*this);
    } catch (std::exception const& error) {
        mod.logError("Frame update failed", error);
    }
}

LL_TYPE_INSTANCE_HOOK(CommandHook, ll::memory::HookPriority::Normal, LoopbackPacketSender,
                      &LoopbackPacketSender::$sendToServer, void, Packet& packet) {
    try {
        if (mod.handlePacket(packet)) return;
    } catch (std::exception const& error) {
        mod.logError("Command handling failed", error);
    }
    origin(packet);
}

bool Mod::load() {
    mSelf = ll::mod::NativeMod::current();
    if (!mSelf) return false;
    mConfigPath = mSelf->getConfigDir() / "config.json";
    try {
        if (!std::filesystem::exists(mConfigPath)) {
            std::filesystem::create_directories(mConfigPath.parent_path());
            auto tmpPath = mConfigPath;
            tmpPath += ".tmp";
            try {
                std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
                out.exceptions(std::ios::failbit | std::ios::badbit);
                out << Json(ConfigData{}).dump(4) << '\n';
                out.close();
                std::filesystem::rename(tmpPath, mConfigPath);
            } catch (...) {
                std::error_code ec;
                std::filesystem::remove(tmpPath, ec);
                throw;
            }
        }
    } catch (std::exception const& error) {
        mSelf->getLogger().warn("Unable to create config.json: {}", error.what());
    }
    reload(true);
    return true;
}

bool Mod::reload(bool force) {
    try {
        std::ifstream in(mConfigPath, std::ios::binary);
        // A bounded read keeps accidental or malformed large files off the frame thread.
        std::string contents(64 * 1024 + 1, '\0');
        in.read(contents.data(), static_cast<std::streamsize>(contents.size()));
        if (!in.eof() || in.bad()) {
            if (force) mSelf->getLogger().warn("Unreadable config.json or file exceeds 64 KiB");
            return false;
        }
        contents.resize(static_cast<std::size_t>(in.gcount()));
        if (!force && mLastConfig == contents) return mLastConfigValid;
        mLastConfig = contents;
        mLastConfigValid = false;

        Json defaults = ConfigData{};
        auto const edited = Json::parse(contents);
        requireConfigTypes(edited, defaults);
        defaults.update(edited, true);
        auto config = defaults.get<ConfigData>();
        sanitize(config);
        if (!parseHotkey(config.toggleKey).valid) {
            mSelf->getLogger().warn("Invalid toggleKey '{}'. The hotkey is unbound.", config.toggleKey);
        }

        std::lock_guard lock(mMutex);
        if (force || mConfig.enabled != config.enabled) mEnabledOverride.reset();
        mConfig = std::move(config);
        applyObservationLocked(mObservation);
        mLastConfigValid = true;
        return true;
    } catch (std::exception const& error) {
        mSelf->getLogger().warn("Unable to reload config.json: {}", error.what());
        return false;
    }
}

bool Mod::enable() {
    if (FrameHook::hook() != 0) {
        mSelf->getLogger().error("Could not install the MinecraftGame update hook");
        return false;
    }
    if (CommandHook::hook() != 0) {
        mSelf->getLogger().error("Could not install the local command hook");
        FrameHook::unhook();
        return false;
    }
    {
        std::lock_guard lock(mMutex);
        mRunning = true;
    }
    try {
        mWorker = std::jthread([this](std::stop_token stop) { watch(stop); });
    } catch (std::exception const& error) {
        mSelf->getLogger().error("Unable to start DynamicFPS: {}", error.what());
        disable();
        return false;
    }
    mSelf->getLogger().info("DynamicFPS enabled");
    return true;
}

bool Mod::disable() {
    {
        std::lock_guard lock(mMutex);
        mRunning = false;
        mPacer.reset();
        mReloadRequested = false;
        mReloadResult.reset();
        mToggleMessagePending = false;
        applyObservationLocked({});
    }
    mFrameWake.notify_all();
    mWorker.request_stop();
    if (mWorker.joinable()) mWorker.join();
    bool const commands = CommandHook::unhook();
    bool const frames = FrameHook::unhook();
    return commands && frames;
}

void Mod::applyObservationLocked(WindowObservation const& obs) {
    mObservation = obs;
    auto const state = resolveState(mConfig, mRunning ? mEnabledOverride : std::optional{false}, obs);
    auto const profile = profileFor(mConfig, state);
    if (state != mState || profile.fpsLimit != mProfile.fpsLimit || profile.volumePercent != mProfile.volumePercent) {
        mSelf->getLogger().debug("Profile: {} ({} FPS, {}% volume)",
                                 toString(state), profile.fpsLimit, profile.volumePercent);
    }
    mState = state;
    if (profile.fpsLimit != mProfile.fpsLimit) mFrameWake.notify_all();
    mProfile = profile;
}

bool Mod::toggleLocked() {
    bool const enabled = !mEnabledOverride.value_or(mConfig.enabled);
    mEnabledOverride = enabled;
    applyObservationLocked(mObservation);
    return enabled;
}

void Mod::watch(std::stop_token stop) {
    HRESULT const com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        std::optional<SessionVolume> audio;
        if (SUCCEEDED(com)) audio.emplace();
        else mSelf->getLogger().warn("Audio session COM initialization failed ({})", com);

        WindowState window;
        std::string binding;
        Hotkey hotkey;
        bool wasDown = false;
        std::optional<FramePacer::clock::time_point> nextConfig;
        FramePacer::clock::time_point nextAudio{};
        int lastVolume = 100;
        while (!stop.stop_requested()) {
            auto const now = FramePacer::clock::now();
            bool reloadRequested;
            {
                std::lock_guard lock(mMutex);
                reloadRequested = std::exchange(mReloadRequested, false);
            }
            if (reloadRequested || !nextConfig || now >= *nextConfig) {
                nextConfig = now + 500ms;
                bool const ok = reload(reloadRequested);
                if (reloadRequested) {
                    std::lock_guard lock(mMutex);
                    mReloadResult = ok;
                }
            }

            auto obs = window.observe();
            int volume;
            {
                std::lock_guard lock(mMutex);
                bool const changed = binding != mConfig.toggleKey;
                if (changed) {
                    binding = mConfig.toggleKey;
                    hotkey = parseHotkey(binding);
                }
                bool const down = window.isHotkeyDown(hotkey);
                if (mRunning && obs.foreground && !obs.minimized && down && !wasDown && !changed) {
                    toggleLocked();
                    mToggleMessagePending = mConfig.showToggleMessages;
                }
                wasDown = down;
                applyObservationLocked(obs);
                volume = mProfile.volumePercent;
            }
            if (audio && (volume != lastVolume || now >= nextAudio)) {
                audio->apply(volume);
                lastVolume = volume;
                nextAudio = now + 500ms;
            }
            std::unique_lock lock(mMutex);
            mWorkerWake.wait_for(lock, stop, 50ms, [this] { return mReloadRequested; });
        }
    } catch (std::exception const& error) {
        mSelf->getLogger().error("DynamicFPS worker stopped: {}", error.what());
        std::lock_guard lock(mMutex);
        mRunning = false;
        applyObservationLocked({});
        mFrameWake.notify_all();
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

void Mod::afterUpdate(MinecraftGame const& game) {
    std::unique_lock lock(mMutex);
    if (!mRunning) return;
    auto const notice = std::exchange(mToggleMessagePending, false)
        ? std::optional{mEnabledOverride.value_or(mConfig.enabled)} : std::nullopt;
    auto const reloaded = std::exchange(mReloadResult, std::nullopt);
    if (notice || reloaded) {
        lock.unlock();
        if (notice) sendLocalMessage(*notice ? "Enabled." : "Disabled.");
        if (reloaded) sendLocalMessage(*reloaded ? "Config reloaded." : "Config reload failed. See the log.");
        lock.lock();
        if (!mRunning) return;
    }

    int const fps = mProfile.fpsLimit;
    if (fps == 0 || (mConfig.fullSpeedWhileLoading &&
                     (game.isShowingLoadingScreen() || game.isRenderingLoadingScreen()))) {
        mPacer.reset();
        return;
    }
    auto const now = FramePacer::clock::now();
    auto const delay = mPacer.markFrame(fps, now);
    if (delay <= FramePacer::clock::duration::zero()) return;
    mFrameWake.wait_until(lock, now + delay, [&] { return !mRunning || mProfile.fpsLimit != fps; });
    if (mRunning) mPacer.commit(FramePacer::clock::now());
}

bool Mod::handlePacket(Packet const& packet) {
    ParsedCommand command;
    switch (packet.getId()) {
    case MinecraftPacketIds::CommandRequest:
        command = parseCommand(static_cast<CommandRequestPacket const&>(packet).mCommand.get());
        break;
    case MinecraftPacketIds::Text:
        command = std::visit([](auto const& body) { return parseCommand(body.mMessage.get()); },
                             static_cast<TextPacket const&>(packet).mBody.get());
        break;
    default:
        return false;
    }

    std::string message;
    {
        std::lock_guard lock(mMutex);
        if (!mRunning) return false;
        switch (command.kind) {
        case CommandKind::NotOurs: return false;
        case CommandKind::Status:
            message = fmt::format("{} | {} | volume {}%", toString(mState),
                                  mProfile.fpsLimit ? fmt::format("{} FPS", mProfile.fpsLimit) : "uncapped",
                                  mProfile.volumePercent);
            break;
        case CommandKind::Toggle:
        case CommandKind::On:
        case CommandKind::Off: {
            bool enabled;
            if (command.kind == CommandKind::Toggle) {
                enabled = toggleLocked();
            } else {
                enabled = command.kind == CommandKind::On;
                mEnabledOverride = enabled;
                applyObservationLocked(mObservation);
            }
            if (mConfig.showToggleMessages) message = enabled ? "Enabled." : "Disabled.";
            break;
        }
        case CommandKind::Reload:
            mReloadRequested = true;
            mWorkerWake.notify_one();
            break;
        case CommandKind::Help:
            message = "/dfps status | on | off | toggle | reload | help";
            break;
        case CommandKind::Invalid:
            message = command.error;
            break;
        }
    }
    if (!message.empty()) sendLocalMessage(message);
    return true;
}

} // namespace
} // namespace dfps

LL_REGISTER_MOD(dfps::Mod, dfps::mod)
