#pragma once

// Game-independent logic, kept free of CommonLib so tests/core_tests.cpp can run it outside Skyrim.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <mutex>
#include <numbers>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ops::core
{
    // ---------------------------------------------------------------------------------------------
    // Settings helpers
    // ---------------------------------------------------------------------------------------------

    // Rounds to the nearest multiple of a_step (if positive), then clamps.
    [[nodiscard]] inline float SnapClamp(float a_value, float a_min, float a_max, float a_step)
    {
        if (a_step > 0.0f) {
            a_value = std::round(a_value / a_step) * a_step;
        }
        return std::clamp(a_value, a_min, a_max);
    }

    [[nodiscard]] inline int SnapClamp(int a_value, int a_min, int a_max, int a_step)
    {
        if (a_step > 1) {
            a_value = static_cast<int>(std::lround(static_cast<double>(a_value) / a_step)) * a_step;
        }
        return std::clamp(a_value, a_min, a_max);
    }

    [[nodiscard]] inline std::string_view Trim(std::string_view a_text)
    {
        constexpr std::string_view whitespace = " \t\r\n";
        const auto first = a_text.find_first_not_of(whitespace);
        if (first == std::string_view::npos) {
            return {};
        }
        return a_text.substr(first, a_text.find_last_not_of(whitespace) - first + 1);
    }

    [[nodiscard]] inline std::int64_t NowMs()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // ---------------------------------------------------------------------------------------------
    // Look math. Skyrim convention: yaw 0 = +Y, positive = clockwise; positive pitch = looking down.
    // ---------------------------------------------------------------------------------------------

    constexpr float Pi = std::numbers::pi_v<float>;

    // A look range of this many degrees (or more) means no limit.
    constexpr int NoLimitRange = 360;

    struct Vec3
    {
        float x{};
        float y{};
        float z{};

        [[nodiscard]] Vec3 Cross(const Vec3& a_other) const
        {
            return { y * a_other.z - z * a_other.y, z * a_other.x - x * a_other.z, x * a_other.y - y * a_other.x };
        }
    };

    struct Angles
    {
        float yaw{};
        float pitch{};
    };

    // Camera axes without roll. Same column layout as a head bone: right, forward, up.
    struct Basis
    {
        Vec3 right;
        Vec3 forward;
        Vec3 up;
    };

    // Wraps to -pi..pi.
    [[nodiscard]] inline float WrapAngle(float a_angle)
    {
        return std::remainder(a_angle, 2.0f * Pi);
    }

    [[nodiscard]] inline float DegToRad(float a_degrees)
    {
        return a_degrees * Pi / 180.0f;
    }

    [[nodiscard]] inline Angles ToAngles(const Vec3& a_forward)
    {
        return { std::atan2(a_forward.x, a_forward.y), std::asin(std::clamp(-a_forward.z, -1.0f, 1.0f)) };
    }

    // Keeps an angle within a total range in degrees, centred on 0. NoLimitRange just wraps.
    [[nodiscard]] inline float ClampToRange(float a_angle, int a_rangeDegrees)
    {
        const float angle = WrapAngle(a_angle);
        if (a_rangeDegrees >= NoLimitRange) {
            return angle;
        }
        const float half = DegToRad(static_cast<float>(a_rangeDegrees) * 0.5f);
        return std::clamp(angle, -half, half);
    }

    // Heading of a head from its forward and up axes. For a roll-free view forward_h = cos(p) * dir and
    // up_h = sin(p) * dir, so this works even when the head points almost straight up or down (lying poses).
    [[nodiscard]] inline float HeadHeading(const Vec3& a_forward, const Vec3& a_up)
    {
        const float pitch = ToAngles(a_forward).pitch;
        const float cp = std::cos(pitch);
        const float sp = std::sin(pitch);
        return std::atan2(a_forward.x * cp + a_up.x * sp, a_forward.y * cp + a_up.y * sp);
    }

    [[nodiscard]] inline Basis FromYawPitch(float a_yaw, float a_pitch)
    {
        const float sy = std::sin(a_yaw), cy = std::cos(a_yaw);
        const float sp = std::sin(a_pitch), cp = std::cos(a_pitch);
        Basis basis;
        basis.right = { cy, -sy, 0.0f };
        basis.forward = { sy * cp, cy * cp, -sp };
        basis.up = basis.right.Cross(basis.forward);
        return basis;
    }

    // How far to move the camera along the look direction (flattened) for a given pitch: nothing when level
    // or looking up, a_distance when looking straight down.
    [[nodiscard]] inline float LookDownPushDistance(float a_pitch, float a_distance)
    {
        return std::max(0.0f, std::sin(a_pitch)) * a_distance;
    }

    // Near clip distance during a POV: the setting, but never further out than the game's own.
    [[nodiscard]] inline float EffectiveNearClip(float a_setting, float a_gameNear)
    {
        return a_gameNear > 0.0f ? std::min(a_setting, a_gameNear) : a_setting;
    }

    // Next POV in the cycle: default camera -> 0 -> 1 -> ... -> default camera.
    // a_current is the index being viewed (or a_count if it's no longer in the list), nothing for the
    // default camera. Returns nothing when the cycle goes back to the default camera.
    [[nodiscard]] inline std::optional<std::size_t> NextPovIndex(std::optional<std::size_t> a_current, std::size_t a_count)
    {
        const std::size_t next = a_current ? *a_current + 1 : 0;
        if (next >= a_count) {
            return std::nullopt;
        }
        return next;
    }

    // The order to visit scenes in: closest first. Scenes at the same distance keep their order.
    [[nodiscard]] inline std::vector<std::size_t> OrderByDistance(const std::vector<float>& a_distances)
    {
        std::vector<std::size_t> order(a_distances.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::stable_sort(order, {}, [&](std::size_t a_index) { return a_distances[a_index]; });
        return order;
    }

    // ---------------------------------------------------------------------------------------------
    // OStim Standalone versions
    // ---------------------------------------------------------------------------------------------

    // A version packed the way SKSE packs plugin versions (REL::Version::pack), which is also how OStim
    // Standalone numbers itself since 7.3: 7.5.2a = 7.5.2.1 = 0x07050021.
    [[nodiscard]] constexpr std::uint32_t PackVersion(std::uint32_t a_major, std::uint32_t a_minor, std::uint32_t a_patch, std::uint32_t a_hotfix)
    {
        return ((a_major & 0xFF) << 24) | ((a_minor & 0xFF) << 16) | ((a_patch & 0xFFF) << 4) | (a_hotfix & 0xF);
    }

    [[nodiscard]] inline std::string VersionText(std::uint32_t a_packed)
    {
        return std::format("{}.{}.{}.{}", a_packed >> 24, (a_packed >> 16) & 0xFF, (a_packed >> 4) & 0xFFF, a_packed & 0xF);
    }

    // OStim 7.3.1 is the first with every ostim_thread_* event this mod reads (scenechanged 7.2d, the end
    // event's JSON 7.3.1). Anything below 7 is OStim SE or OStim NG.
    inline constexpr std::uint32_t OStimMinimumVersion = PackVersion(7, 3, 1, 0);
    inline constexpr std::uint32_t OStimFirstStandalone = PackVersion(7, 0, 0, 0);

    // The ThreadInterface ABI the vendored headers (OStim 7.5.2a) describe, and the newest OStim checked to have it.
    inline constexpr std::uint32_t OStimThreadAbi = 3;
    inline constexpr std::uint32_t OStimNewestKnownVersion = PackVersion(7, 5, 2, 1);

    // ThreadInterface::getVersion() returned a small ABI number up to 7.5b (1, 2, then 3 from 7.5a) and the
    // packed plugin version from 7.5c (0x07050003) on. Maps either to an ABI number, or nothing for a version
    // newer than this build knows, whose interface may have changed.
    [[nodiscard]] constexpr std::optional<std::uint32_t> OStimAbiFromInterfaceVersion(std::uint32_t a_reported)
    {
        constexpr std::uint32_t firstPacked = PackVersion(7, 5, 0, 3);
        if (a_reported < PackVersion(1, 0, 0, 0)) {
            return a_reported;
        }
        if (a_reported >= firstPacked && a_reported <= OStimNewestKnownVersion) {
            return OStimThreadAbi;
        }
        return std::nullopt;
    }

    // ---------------------------------------------------------------------------------------------
    // OStim threads
    // ---------------------------------------------------------------------------------------------

    // OThread.psc: the thread containing the player always has the ID 0.
    inline constexpr int PlayerThreadId = 0;

    // Thread ID from an OStim mod event's numArg, which carries it as a float.
    [[nodiscard]] inline std::optional<int> ThreadIdFromArg(float a_arg)
    {
        if (!std::isfinite(a_arg) || a_arg < -0.5f || a_arg > 1.0e6f) {
            return std::nullopt;
        }
        return static_cast<int>(std::lround(a_arg));
    }

    // One running OStim thread, as its events describe it.
    struct ThreadState
    {
        int id{ -1 };
        bool playing{ false };            // a scene (OStim node) has started
        bool castKnown{ false };
        std::vector<std::uint32_t> cast;  // actor FormIDs, in OStim's position order
        std::uint64_t ticket{ 0 };        // the cast request whose answer is still accepted

        bool operator==(const ThreadState&) const = default;
    };

    // Every running OStim thread, built from OStim's start, scene-changed and end reports. Safe from any
    // thread: OStim reports on the main thread, Papyrus threads and its own background threads, and only the
    // main thread reads. It holds FormIDs, never an OStim object, so nothing dangles once OStim deletes a thread.
    //
    // A report may come with the cast (native interface) or without it (mod events). Without it, the report
    // returns a ticket: ask OStim for the cast and hand the answer to OnCast with that ticket. An answer to an
    // older request, or for a thread that has ended since, is dropped.
    //
    // Order: OStim's native listeners report a thread's first scene before its start; the mod events report
    // the start first. Both are handled.
    class ThreadTable
    {
    public:
        std::optional<std::uint64_t> OnStart(int a_id, std::optional<std::vector<std::uint32_t>> a_cast, bool a_scenePlaying)
        {
            const std::scoped_lock lock(_lock);
            auto [it, created] = _threads.try_emplace(a_id);
            auto& thread = it->second;
            if (created) {
                thread.id = a_id;
            }
            thread.playing = thread.playing || a_scenePlaying;
            return Update(thread, std::move(a_cast));
        }

        std::optional<std::uint64_t> OnSceneChanged(int a_id, std::optional<std::vector<std::uint32_t>> a_cast)
        {
            const std::scoped_lock lock(_lock);
            auto& thread = _threads[a_id];
            thread.id = a_id;
            thread.playing = true;
            return Update(thread, std::move(a_cast));
        }

        // Returns false when the answer no longer counts.
        bool OnCast(int a_id, std::uint64_t a_ticket, std::vector<std::uint32_t> a_cast)
        {
            const std::scoped_lock lock(_lock);
            const auto it = _threads.find(a_id);
            if (it == _threads.end() || it->second.ticket != a_ticket) {
                return false;
            }
            it->second.cast = std::move(a_cast);
            it->second.castKnown = true;
            return true;
        }

        void OnEnd(int a_id)
        {
            const std::scoped_lock lock(_lock);
            _threads.erase(a_id);
            _ended.push_back(a_id);
        }

        // Forgets every thread, for a game load. OStim drops its threads on a load without ending them.
        void Clear()
        {
            const std::scoped_lock lock(_lock);
            _threads.clear();
            _ended.clear();
        }

        struct Snapshot
        {
            std::vector<ThreadState> threads;  // by thread ID
            std::vector<int> ended;            // threads that ended since the last Take, in order
        };

        // The running threads now, and which threads ended since the last call.
        [[nodiscard]] Snapshot Take()
        {
            const std::scoped_lock lock(_lock);
            Snapshot snapshot;
            snapshot.threads.reserve(_threads.size());
            for (const auto& [id, thread] : _threads) {
                snapshot.threads.push_back(thread);
            }
            snapshot.ended.swap(_ended);
            return snapshot;
        }

    private:
        // A known cast is kept until the new one arrives, so a scene change doesn't blank the cast.
        std::optional<std::uint64_t> Update(ThreadState& a_thread, std::optional<std::vector<std::uint32_t>> a_cast)
        {
            a_thread.ticket = _nextTicket++;
            if (a_cast) {
                a_thread.cast = std::move(*a_cast);
                a_thread.castKnown = true;
                return std::nullopt;
            }
            return a_thread.ticket;
        }

        std::mutex _lock;
        std::map<int, ThreadState> _threads;
        std::vector<int> _ended;
        std::uint64_t _nextTicket{ 1 };  // never reset, so an answer from before a Clear can't match
    };

    // ---------------------------------------------------------------------------------------------
    // Keys
    // ---------------------------------------------------------------------------------------------

    constexpr std::uint32_t UnboundKey = 0;
    constexpr std::uint32_t EscapeKey = 1;
    constexpr std::uint32_t MaxKeyboardKey = 255;

    // A DirectInput scan code as a readable label.
    [[nodiscard]] inline std::string KeyName(std::uint32_t a_key)
    {
        struct Entry
        {
            std::uint32_t key;
            std::string_view name;
        };
        static constexpr Entry names[]{
            { 0x01, "Esc" }, { 0x02, "1" }, { 0x03, "2" }, { 0x04, "3" }, { 0x05, "4" }, { 0x06, "5" }, { 0x07, "6" }, { 0x08, "7" },
            { 0x09, "8" }, { 0x0A, "9" }, { 0x0B, "0" }, { 0x0C, "-" }, { 0x0D, "=" }, { 0x0E, "Backspace" }, { 0x0F, "Tab" },
            { 0x10, "Q" }, { 0x11, "W" }, { 0x12, "E" }, { 0x13, "R" }, { 0x14, "T" }, { 0x15, "Y" }, { 0x16, "U" }, { 0x17, "I" },
            { 0x18, "O" }, { 0x19, "P" }, { 0x1A, "[" }, { 0x1B, "]" }, { 0x1C, "Enter" }, { 0x1D, "Left Ctrl" },
            { 0x1E, "A" }, { 0x1F, "S" }, { 0x20, "D" }, { 0x21, "F" }, { 0x22, "G" }, { 0x23, "H" }, { 0x24, "J" }, { 0x25, "K" },
            { 0x26, "L" }, { 0x27, ";" }, { 0x28, "'" }, { 0x29, "`" }, { 0x2A, "Left Shift" }, { 0x2B, "\\" },
            { 0x2C, "Z" }, { 0x2D, "X" }, { 0x2E, "C" }, { 0x2F, "V" }, { 0x30, "B" }, { 0x31, "N" }, { 0x32, "M" }, { 0x33, "," },
            { 0x34, "." }, { 0x35, "/" }, { 0x36, "Right Shift" }, { 0x37, "Num *" }, { 0x38, "Left Alt" }, { 0x39, "Space" },
            { 0x3A, "Caps Lock" }, { 0x3B, "F1" }, { 0x3C, "F2" }, { 0x3D, "F3" }, { 0x3E, "F4" }, { 0x3F, "F5" }, { 0x40, "F6" },
            { 0x41, "F7" }, { 0x42, "F8" }, { 0x43, "F9" }, { 0x44, "F10" }, { 0x45, "Num Lock" }, { 0x46, "Scroll Lock" },
            { 0x47, "Num 7" }, { 0x48, "Num 8" }, { 0x49, "Num 9" }, { 0x4A, "Num -" }, { 0x4B, "Num 4" }, { 0x4C, "Num 5" },
            { 0x4D, "Num 6" }, { 0x4E, "Num +" }, { 0x4F, "Num 1" }, { 0x50, "Num 2" }, { 0x51, "Num 3" }, { 0x52, "Num 0" },
            { 0x53, "Num ." }, { 0x56, "<>" }, { 0x57, "F11" }, { 0x58, "F12" }, { 0x9C, "Num Enter" }, { 0x9D, "Right Ctrl" },
            { 0xB5, "Num /" }, { 0xB7, "Print Screen" }, { 0xB8, "Right Alt" }, { 0xC5, "Pause" }, { 0xC7, "Home" }, { 0xC8, "Up" },
            { 0xC9, "Page Up" }, { 0xCB, "Left" }, { 0xCD, "Right" }, { 0xCF, "End" }, { 0xD0, "Down" }, { 0xD1, "Page Down" },
            { 0xD2, "Insert" }, { 0xD3, "Delete" },
        };
        if (a_key == UnboundKey) {
            return "None";
        }
        const auto it = std::ranges::find(names, a_key, &Entry::key);
        return it != std::ranges::end(names) ? std::string(it->name) : std::format("Key {}", a_key);
    }
}
