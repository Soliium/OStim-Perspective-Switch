#pragma once

#include "Core.h"
#include "OStim/ISceneProvider.h"

namespace ops
{
    // Turns OStim's thread reports into the scene state the POV reads. Shared by the native and the
    // events-only provider, which differ only in how the reports and the casts arrive.
    //
    // Every thread is tracked, not just the player's, so Player only off can reach NPC scenes. Nothing is
    // polled from OStim: the reports fill a thread table, and Poll() reads that table on the main thread.
    class OStimProvider : public ISceneProvider
    {
    public:
        // Looks up OStim.esp's forms. Call on the main thread before registering for events.
        void LoadForms();

        bool Poll() override;
        void Reset() override;
        [[nodiscard]] bool ConsumeDirty() override { return _dirty.exchange(false); }

        [[nodiscard]] bool InScene() const override { return _threadIndex >= 0; }
        [[nodiscard]] bool IsPlaying() const override { return InScene() && _playing && !_finishing; }
        [[nodiscard]] bool IsFinishing() const override { return InScene() && _finishing; }
        [[nodiscard]] bool IsPaused() const override { return false; }

        [[nodiscard]] int ThreadIndex() const override { return _threadIndex; }
        [[nodiscard]] const std::vector<Participant>& Participants() const override { return _participants; }

        [[nodiscard]] std::vector<SceneInfo> ReadAllScenes() override;

    protected:
        // Any thread: OStim reported something, so the next frame polls.
        void MarkDirty() { _dirty.store(true); }

        core::ThreadTable _table;

    private:
        struct Cast
        {
            std::vector<Participant> participants;
            bool hasChild{ false };
            bool hasPlayer{ false };
        };

        [[nodiscard]] Cast BuildCast(const core::ThreadState& a_thread) const;
        [[nodiscard]] ParticipantKind Classify(RE::Actor* a_actor) const;
        // Logs a child scene once per thread, not on every read.
        void NoteChild(int a_thread, bool a_hasChild);

        std::atomic<bool> _dirty{ true };

        // Main thread only from here on.
        RE::TESFaction* _schlongFaction{ nullptr };
        std::vector<core::ThreadState> _threads;  // as of the last Poll, by thread ID
        std::vector<int> _childWarned;

        int _threadIndex{ -1 };
        bool _playing{ false };
        bool _finishing{ false };
        std::vector<Participant> _participants;
    };
}
