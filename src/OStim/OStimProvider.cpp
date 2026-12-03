#include "OStim/OStimProvider.h"

namespace ops
{
    namespace
    {
        constexpr auto OStimPlugin = "OStim.esp"sv;

        // OStim.esp OStimSchlongifiedFaction (checked in the 7.5.2a ESP). OStim adds every scene actor with a
        // penis to it when the thread starts (ThreadActor constructor, CompatibilityTable::hasSchlong: OStim's
        // actor properties, then SoS, then TNG, then the base sex), and removes it when the actor is freed.
        constexpr RE::FormID SchlongifiedFactionID = 0xE9C;

        std::string_view KindName(ParticipantKind a_kind)
        {
            switch (a_kind) {
            case ParticipantKind::Male:
                return "M"sv;
            case ParticipantKind::Female:
                return "F"sv;
            case ParticipantKind::Futa:
                return "Futa"sv;
            default:
                return "Creature"sv;
            }
        }

        std::string Describe(const std::vector<Participant>& a_participants)
        {
            std::string text;
            for (const auto& participant : a_participants) {
                const auto actor = participant.handle.get();
                if (!text.empty()) {
                    text += ", ";
                }
                text += std::format("{}({})", actor ? actor->GetDisplayFullName() : "<unloaded>", KindName(participant.kind));
            }
            return text;
        }
    }

    void OStimProvider::LoadForms()
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        _schlongFaction = data ? data->LookupForm<RE::TESFaction>(SchlongifiedFactionID, OStimPlugin) : nullptr;
        if (_schlongFaction) {
            logger::info("Scene: futa detection uses OStimSchlongifiedFaction");
        } else {
            logger::warn("Scene: OStimSchlongifiedFaction not found in OStim.esp, futa actors count as female");
        }
    }

    ParticipantKind OStimProvider::Classify(RE::Actor* a_actor) const
    {
        if (!a_actor->HasKeywordString("ActorTypeNPC"sv)) {
            return ParticipantKind::Creature;
        }
        const auto* base = a_actor->GetActorBase();
        if (!base || base->GetSex() != RE::SEX::kFemale) {
            return ParticipantKind::Male;
        }
        return _schlongFaction && a_actor->IsInFaction(_schlongFaction) ? ParticipantKind::Futa : ParticipantKind::Female;
    }

    OStimProvider::Cast OStimProvider::BuildCast(const core::ThreadState& a_thread) const
    {
        Cast result;
        for (const auto id : a_thread.cast) {
            auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
            if (!actor) {
                continue;
            }
            result.hasChild = result.hasChild || actor->IsChild();
            result.hasPlayer = result.hasPlayer || actor->IsPlayerRef();
            result.participants.push_back({ actor->GetHandle(), Classify(actor) });
        }
        return result;
    }

    void OStimProvider::NoteChild(int a_thread, bool a_hasChild)
    {
        const auto it = std::ranges::find(_childWarned, a_thread);
        if (!a_hasChild) {
            if (it != _childWarned.end()) {
                _childWarned.erase(it);
            }
        } else if (it == _childWarned.end()) {
            _childWarned.push_back(a_thread);
            logger::warn("Scene: thread {} includes a child actor, ignoring this scene", a_thread);
        }
    }

    std::vector<SceneInfo> OStimProvider::ReadAllScenes()
    {
        std::vector<SceneInfo> scenes;
        for (const auto& thread : _threads) {
            if (!thread.castKnown) {
                continue;
            }
            auto cast = BuildCast(thread);
            NoteChild(thread.id, cast.hasChild);
            if (!cast.hasChild && !cast.participants.empty()) {
                scenes.push_back({ thread.id, std::move(cast.participants) });
            }
        }
        return scenes;
    }

    bool OStimProvider::Poll()
    {
        auto snapshot = _table.Take();
        _threads = std::move(snapshot.threads);
        for (const auto id : snapshot.ended) {
            logger::debug("Scene: OStim thread {} ended", id);
            std::erase(_childWarned, id);
        }

        int threadIndex = -1;
        bool playing = false;
        std::vector<Participant> participants;
        const auto player = std::ranges::find(_threads, core::PlayerThreadId, &core::ThreadState::id);
        if (player != _threads.end() && player->castKnown) {
            auto cast = BuildCast(*player);
            NoteChild(player->id, cast.hasChild);
            // OStim keeps thread 0 for scenes with the player, so the player check is only a safeguard.
            if (!cast.hasChild && cast.hasPlayer) {
                threadIndex = player->id;
                playing = player->playing;
                participants = std::move(cast.participants);
            }
        }

        // The player's thread just closed and nothing replaced it: report it as finishing for this poll,
        // and as ended on the next one, which runs next frame.
        const bool playerEnded = std::ranges::contains(snapshot.ended, core::PlayerThreadId);
        if (playerEnded && threadIndex < 0 && _threadIndex >= 0 && !_finishing) {
            _finishing = true;
            MarkDirty();
            logger::info("Scene finishing: thread={}", _threadIndex);
            return true;
        }
        const bool wasFinishing = std::exchange(_finishing, false);
        _playing = playing;

        if (!wasFinishing && threadIndex == _threadIndex && participants == _participants) {
            return false;
        }

        if (threadIndex < 0) {
            if (_threadIndex >= 0) {
                logger::info("Scene ended: thread={}", _threadIndex);
            }
        } else if (_threadIndex >= 0 && !wasFinishing) {
            logger::info("Scene changed: thread={} actors=[{}]", threadIndex, Describe(participants));
        } else {
            logger::info("Scene started: thread={} actors=[{}]", threadIndex, Describe(participants));
        }
        _threadIndex = threadIndex;
        _participants = std::move(participants);
        return true;
    }

    void OStimProvider::Reset()
    {
        _table.Clear();
        _threads.clear();
        _childWarned.clear();
        _threadIndex = -1;
        _playing = false;
        _finishing = false;
        _participants.clear();
        _dirty.store(true);
    }
}
