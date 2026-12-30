#include "FreezeRecorder.h"

#include "AtomicFile.h"
#include "TextMatch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iterator>
#include <system_error>

namespace GroundEffects {

using nlohmann::json;
using namespace std::chrono_literals;

namespace {

constexpr float kRange = 1500.0f;                 // world units around the player
constexpr auto  kCheckEvery = 50ms;               // reading the player's debuffs
constexpr auto  kHistory = 5s;                    // how long an entity that is gone is remembered
constexpr auto  kPause = 3s;                      // between two recordings
constexpr std::chrono::milliseconds kStages[] = { 0ms, 200ms, 600ms, 1200ms };
constexpr size_t kMaxFiles = 30;
constexpr int    kMaxReadAttempts = 5;

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = ::WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(n, 0)), '\0');
    if (n > 0) ::WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

int Ms(FreezeRecorder::Clock::duration d) {
    return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(d).count());
}

float Distance(const PluginSDK::Entity& e, float x, float y) {
    const float d = std::hypot(e.WorldX - x, e.WorldY - y);
    return std::isfinite(d) ? d : kRange * 2.0f;
}

json BuffList(const PluginSDK::Context& ctx, uintptr_t buffs) {
    json out = json::array();
    if (!buffs) return out;
    for (const PluginSDK::Buff& b : ctx.Components.EnumerateBuffs(buffs))
        out.push_back({ { "id", b.Name }, { "left", b.TimeLeft }, { "total", b.TotalTime }, { "source", b.SourceEntityId } });
    return out;
}

json GroundJson(const PluginSDK::GroundEffect& g) {
    if (!g.Valid) return nullptr;
    return { { "type", g.TypeId }, { "radius", g.Radius }, { "end", g.EndEffect }, { "visual1", g.BuffVisual1 },
             { "visual2", g.BuffVisual2 }, { "model", g.AoFile } };
}

json Describe(const PluginSDK::Context& ctx, const PluginSDK::Entity& e, float distance) {
    const auto& c = e.Components;
    json j{ { "id", e.Id }, { "path", Utf8(e.Path) }, { "type", static_cast<int>(e.EntityType) },
            { "subtype", static_cast<int>(e.EntitySubtype) }, { "state", static_cast<int>(e.EntityState) },
            { "rarity", e.Rarity }, { "reaction", e.Reaction }, { "distance", distance },
            { "x", e.WorldX }, { "y", e.WorldY }, { "z", e.WorldZ }, { "sleeping", e.IsSleeping } };
    if (c.HasLife()) j["hp"] = { e.CurrentHP, e.MaxHP };
    if (c.HasAnimated()) j["animated"] = ctx.Components.ReadAnimated(c.Animated).Path;
    if (c.HasActor()) j["animation"] = ctx.Components.ReadActor(c.Actor).AnimationName;
    if (c.HasRender()) {
        const PluginSDK::Render r = ctx.Components.ReadRender(c.Render);
        if (r.Valid) j["bounds"] = { r.ModelBoundsX, r.ModelBoundsY, r.ModelBoundsZ };
    }
    j["dies_after_time"] = c.HasDiesAfterTime();
    if (const json g = GroundJson(ctx.Components.ReadGroundEffect(e.Address)); !g.is_null()) j["ground"] = g;
    // Of other players nothing but their place is written.
    if (e.EntityType == PluginSDK::EntityType::Player) return j;
    if (c.HasBuffs()) j["buffs"] = BuffList(ctx, c.Buffs);
    if (c.HasOMP()) {
        json mods = json::array();
        for (const PluginSDK::MonsterMod& m : ctx.Components.EnumerateMonsterMods(c.OMP)) mods.push_back(m.Id);
        j["mods"] = std::move(mods);
    }
    return j;
}

// The names carry date and time, so the first ones are the oldest.
void DropOldFiles(const std::filesystem::path& dir) {
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::wstring name = it->path().filename().wstring();
        if (name.starts_with(L"freeze-") && name.ends_with(L".json")) files.push_back(it->path());
    }
    if (files.size() <= kMaxFiles) return;
    std::sort(files.begin(), files.end());
    for (size_t i = 0; i + kMaxFiles < files.size(); ++i) std::filesystem::remove(files[i], ec);
}

} // namespace

bool IsFreezeDebuff(std::string_view buffId) {
    const std::string id = GroundText::ToLower(buffId);
    for (const char* other : { "recently", "just_frozen", "damage", "number_of", "hideout", "claws", "brittle", "resistance" })
        if (id.find(other) != std::string::npos) return false;
    return id.find("frozen") != std::string::npos || id.find("time_stop") != std::string::npos ||
           id.find("stasis") != std::string::npos;
}

void FreezeRecorder::Observe(const PluginSDK::Context& ctx, const std::vector<PluginSDK::Entity>& entities,
                             float playerX, float playerY, Clock::time_point now) {
    for (const PluginSDK::Entity& e : entities) {
        if (!e.IsValid || e.Address == 0) continue;
        const float distance = Distance(e, playerX, playerY);
        if (distance > kRange) continue;
        auto [it, inserted] = m_Seen.try_emplace(e.Id);
        Seen& s = it->second;
        if (inserted || s.address != e.Address) {
            s = Seen{};
            s.address = e.Address;
            s.path = Utf8(e.Path);
            s.first = now;
            s.nearest = distance;
            if (e.Components.HasAnimated()) s.animated = ctx.Components.ReadAnimated(e.Components.Animated).Path;
        }
        // Read while it is there: once it is gone its kind can no longer be asked for.
        if (s.ground.is_null() && s.readAttempts < kMaxReadAttempts && GroundText::LooksLikeGroundEffectPath(e.Path)) {
            ++s.readAttempts;
            s.ground = GroundJson(ctx.Components.ReadGroundEffect(e.Address));
        }
        s.x = e.WorldX;
        s.y = e.WorldY;
        s.distance = distance;
        s.nearest = std::min(s.nearest, distance);
        s.last = now;
    }
    std::erase_if(m_Seen, [now](const auto& item) { return now - item.second.last > kHistory; });
}

void FreezeRecorder::Tick(const PluginSDK::Context& ctx, bool enabled, const std::filesystem::path& dumpDir,
                          Clock::time_point now) {
    if (!enabled) {
        Stop(ctx);
        return;
    }
    try {
        if (m_Active && now - m_Start >= kStages[m_Stage]) {
            AddList(ctx, now);
            if (++m_Stage >= std::size(kStages)) Finish(ctx);
        }
        if (now < m_NextCheck) return;
        m_NextCheck = now + kCheckEvery;

        const PluginSDK::Entity player = ctx.Entities.GetPlayer();
        const PluginSDK::Buff* cause = nullptr;
        std::vector<PluginSDK::Buff> buffs;
        if (player.Components.HasBuffs()) buffs = ctx.Components.EnumerateBuffs(player.Components.Buffs);
        for (const PluginSDK::Buff& b : buffs)
            if (IsFreezeDebuff(b.Name)) { cause = &b; break; }
        if (cause && !m_WasFrozen && !m_Active && now >= m_NotBefore) Begin(ctx, player, *cause, dumpDir, now);
        m_WasFrozen = cause != nullptr;
    } catch (const std::exception&) {
        // Out of memory: this recording is lost, the game goes on.
        m_Active = false;
        m_Record = nullptr;
        ctx.Overlay.SetEntityScanFlags(0);
        ctx.Overlay.SetIncludeSleepingEntities(false);
    }
}

void FreezeRecorder::Begin(const PluginSDK::Context& ctx, const PluginSDK::Entity& player, const PluginSDK::Buff& cause,
                           const std::filesystem::path& dumpDir, Clock::time_point now) {
    m_Dir = dumpDir;
    m_Start = now;
    m_NotBefore = now + kPause;
    m_Record = { { "version", 1 }, { "debuff", cause.Name }, { "source_id", cause.SourceEntityId },
                 { "player", { { "id", player.Id }, { "x", player.WorldX }, { "y", player.WorldY }, { "z", player.WorldZ } } },
                 { "source", nullptr }, { "lists", json::array() }, { "before", json::array() } };
    // Who gave the debuff, wherever it is.
    if (cause.SourceEntityId != 0)
        if (const auto source = ctx.Entities.FindById(cause.SourceEntityId))
            m_Record["source"] = Describe(ctx, *source, Distance(*source, player.WorldX, player.WorldY));
    for (const auto& [id, s] : m_Seen) {
        json j{ { "id", id }, { "path", s.path }, { "x", s.x }, { "y", s.y }, { "distance", s.distance },
                { "nearest", s.nearest }, { "first_ms", Ms(s.first - now) }, { "last_ms", Ms(s.last - now) } };
        if (!s.animated.empty()) j["animated"] = s.animated;
        if (!s.ground.is_null()) j["ground"] = s.ground;
        m_Record["before"].push_back(std::move(j));
    }
    m_Active = true;
    m_Stage = 0;
    AddList(ctx, now);
    m_Stage = 1;
    ctx.Overlay.SetIncludeSleepingEntities(true);
    ctx.Overlay.SetEntityScanFlags(PluginSDK::EntityScan::IncludeSleeping);
}

void FreezeRecorder::AddList(const PluginSDK::Context& ctx, Clock::time_point now) {
    const PluginSDK::Entity player = ctx.Entities.GetPlayer();
    json entities = json::array();
    ctx.Entities.Enumerate([&](const PluginSDK::Entity& e) {
        const float distance = Distance(e, player.WorldX, player.WorldY);
        if (e.Address != 0 && e.Id != player.Id && distance <= kRange && e.EntityType != PluginSDK::EntityType::Item)
            entities.push_back(Describe(ctx, e, distance));
        return true;
    });
    m_Record["lists"].push_back({ { "ms", Ms(now - m_Start) }, { "x", player.WorldX }, { "y", player.WorldY },
                                  { "buffs", BuffList(ctx, player.Components.Buffs) }, { "entities", std::move(entities) } });
}

void FreezeRecorder::Finish(const PluginSDK::Context& ctx) {
    ctx.Overlay.SetEntityScanFlags(0);
    ctx.Overlay.SetIncludeSleepingEntities(false);
    m_Active = false;
    SYSTEMTIME t{};
    ::GetLocalTime(&t);
    char name[64];
    std::snprintf(name, sizeof(name), "freeze-%04d%02d%02d-%02d%02d%02d-%03d.json", t.wYear, t.wMonth, t.wDay, t.wHour,
                  t.wMinute, t.wSecond, t.wMilliseconds);
    const std::string text = m_Record.dump(1, ' ', false, json::error_handler_t::replace);
    m_Record = nullptr;
    m_WriteFailed = m_Dir.empty() || !AtomicFile::WriteAll(m_Dir / name, text);
    if (m_WriteFailed) {
        ctx.Log.Warn("Ground Effects: the recording of a freeze could not be written to the dumps folder");
        return;
    }
    ++m_Written;
    m_LastFile = name;
    DropOldFiles(m_Dir);
}

void FreezeRecorder::Stop(const PluginSDK::Context& ctx) {
    if (m_Active) {
        try {
            Finish(ctx);
        } catch (const std::exception&) {
            m_Active = false;
        }
    }
    m_Seen.clear();
    m_WasFrozen = false;
}

} // namespace GroundEffects
