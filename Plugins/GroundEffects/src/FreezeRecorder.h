// Records what is around the player when something freezes them, to find out what caused it: a file
// per freeze in <plugin>/dumps. Nothing is guessed and nothing is drawn from it.
//
// Two sources, because the cause may vanish the moment it works: the Renderable entities of the
// scanner's passes of the last seconds (Observe), and the full entity list at the freeze and shortly
// after it. The later lists are the host's wider ones (Useless and sleeping entities), requested only
// while a freeze is being recorded.
#pragma once

#include "../../../POEFixer/plugin_sdk/PluginSDK.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace GroundEffects {

// The debuffs that stop the player, by buff id: "frozen" (the ailment), "Sanctum_frozen",
// "time_stop_debuff" and relatives, not the counters around them ("was_just_frozen").
bool IsFreezeDebuff(std::string_view buffId);

class FreezeRecorder {
public:
    using Clock = std::chrono::steady_clock;

    // Once per frame in game.
    void Tick(const PluginSDK::Context& ctx, bool enabled, const std::filesystem::path& dumpDir, Clock::time_point now);
    // The entity list of a scanner pass.
    void Observe(const PluginSDK::Context& ctx, const std::vector<PluginSDK::Entity>& entities, float playerX,
                 float playerY, Clock::time_point now);
    // Leaving the game, disable: writes a started recording and forgets the history.
    void Stop(const PluginSDK::Context& ctx);

    int Written() const { return m_Written; }
    const std::string& LastFile() const { return m_LastFile; }
    bool WriteFailed() const { return m_WriteFailed; }

private:
    struct Seen {
        uintptr_t         address = 0;
        std::string       path, animated;
        nlohmann::json    ground;            // its ground effect, once readable
        int               readAttempts = 0;
        float             x = 0.0f, y = 0.0f, distance = 0.0f, nearest = 0.0f;
        Clock::time_point first{}, last{};
    };

    void Begin(const PluginSDK::Context& ctx, const PluginSDK::Entity& player, const PluginSDK::Buff& cause,
               const std::filesystem::path& dumpDir, Clock::time_point now);
    void AddList(const PluginSDK::Context& ctx, Clock::time_point now);
    void Finish(const PluginSDK::Context& ctx);

    std::unordered_map<uint32_t, Seen> m_Seen;
    nlohmann::json        m_Record;
    std::filesystem::path m_Dir;
    bool                  m_Active = false;
    size_t                m_Stage = 0;
    Clock::time_point     m_Start{};
    Clock::time_point     m_NextCheck{};
    Clock::time_point     m_NotBefore{};
    bool                  m_WasFrozen = false;
    int                   m_Written = 0;
    bool                  m_WriteFailed = false;
    std::string           m_LastFile;
};

} // namespace GroundEffects
