#pragma once

#include "OStim/OStimProvider.h"

#include <PluginInterface/Threading/ThreadInterface.h>

namespace ops
{
    // OStim Standalone's native thread interface (ABI 3: OStim 7.5a to 7.5.2a). Its start, scene-changed
    // and stop listeners fire for every thread and come with the thread's cast, so nothing is polled.
    //
    // OStim calls these listeners on the main thread, a Papyrus thread or its own background threads, and
    // deletes a thread right after its stop listeners. A listener only copies the thread's ID and actor
    // FormIDs into the thread table; it never calls a game function and never keeps the thread.
    //
    // OStim keeps the listener pointers for the rest of the session and can't unregister them, so this
    // object must never be destroyed (see Providers.cpp).
    class OStimNativeProvider final : public OStimProvider
    {
    public:
        explicit OStimNativeProvider(OStim::ThreadInterface* a_threads) :
            _threads(a_threads)
        {}

        [[nodiscard]] std::string_view Name() const override { return "OStim Standalone (native)"sv; }

        // Registers the listeners. Call once, on the main thread.
        void Init();

    private:
        enum class Report
        {
            Start,
            SceneChanged,
            End
        };

        class Listener final : public OStim::ThreadEventListener
        {
        public:
            Listener(OStimNativeProvider* a_owner, Report a_report) :
                _owner(a_owner),
                _report(a_report)
            {}

            void listen(OStim::Thread* a_thread) override { _owner->OnThread(_report, a_thread); }

        private:
            OStimNativeProvider* _owner;
            Report _report;
        };

        // Any thread. Only copies data out of a_thread.
        void OnThread(Report a_report, OStim::Thread* a_thread);

        OStim::ThreadInterface* _threads;
        Listener _start{ this, Report::Start };
        Listener _sceneChanged{ this, Report::SceneChanged };
        Listener _stop{ this, Report::End };
    };
}
