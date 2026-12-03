#pragma once

namespace ops
{
    enum class ParticipantKind
    {
        Male,
        Female,
        Futa,  // female base sex, and OStim counts the actor as having a penis (OStimSchlongifiedFaction)
        Creature
    };

    struct Participant
    {
        RE::ActorHandle handle;
        ParticipantKind kind{ ParticipantKind::Male };

        bool operator==(const Participant&) const = default;
    };

    // One OStim thread and its actors, in OStim's position order.
    struct SceneInfo
    {
        int threadIndex{ -1 };
        std::vector<Participant> participants;
    };

    // The OStim scene the player is in, if any, and on request every other scene running.
    // One implementation per way of reaching OStim, picked at kDataLoaded.
    // Everything except event handling runs on the main thread.
    class ISceneProvider
    {
    public:
        virtual ~ISceneProvider() = default;

        // "OStim Standalone (native)", "OStim Standalone (events only)" or "none".
        [[nodiscard]] virtual std::string_view Name() const = 0;

        // Applies what OStim reported since the last call. Returns true when the player's thread or its
        // cast changed.
        virtual bool Poll() = 0;

        // Forgets every scene, for a game load.
        virtual void Reset() = 0;

        // True once after an OStim event arrived, as a hint to poll now.
        [[nodiscard]] virtual bool ConsumeDirty() = 0;

        [[nodiscard]] virtual bool InScene() const = 0;
        // The player's thread is running a scene (an OStim node has started).
        [[nodiscard]] virtual bool IsPlaying() const = 0;
        // OStim is closing the player's thread. Only true for the one poll that sees the thread end:
        // OStim announces nothing earlier (its end fade fires no event).
        [[nodiscard]] virtual bool IsFinishing() const = 0;
        // The player is out of a scene that's still running. OStim has no such state: taking the player out
        // ends the thread and starts another one (ThreadManager::migrateThread), so this is always false.
        [[nodiscard]] virtual bool IsPaused() const = 0;

        // OStim's thread ID. The player's thread is always 0.
        [[nodiscard]] virtual int ThreadIndex() const = 0;
        [[nodiscard]] virtual const std::vector<Participant>& Participants() const = 0;

        // Every thread that has actors in a scene right now, the player's included, in thread ID order.
        // Scenes with a child actor are left out. Doesn't change the player's scene state.
        [[nodiscard]] virtual std::vector<SceneInfo> ReadAllScenes() = 0;
    };

    namespace Scene
    {
        // Asks OStim.dll for its native thread interface. Call once on kPostPostLoad.
        void RequestNativeInterface();

        // Picks the provider for what's installed and logs the choice. Call once on kDataLoaded.
        void Initialize();

        // The active provider. A no-op provider before Initialize or when OStim isn't usable.
        [[nodiscard]] ISceneProvider& Get();
    }
}
