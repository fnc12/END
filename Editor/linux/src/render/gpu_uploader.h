#pragma once

#include <gdkmm/glcontext.h>
#include <glibmm/dispatcher.h>

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace end_editor::client {

    // Makes GL objects off the UI thread: a thread of its own with a GL context of the view's display (GDK's contexts of a
    // display share their objects), so a new map's terrain, terrain texture and models are uploaded while the UI goes
    // on, as the Windows client does. A job runs there with that context current; once the GL work is finished
    // (glFinish: the objects are complete for the view's context) its `done` runs on the UI thread.
    class GpuUploader {
      public:
        using Job = std::function<std::function<void()>()>;

        // `context`: made from the view's surface and realized (on the UI thread).
        explicit GpuUploader(Glib::RefPtr<Gdk::GLContext> context);

        GpuUploader(const GpuUploader&) = delete;

        GpuUploader& operator=(const GpuUploader&) = delete;

        // Ends the thread after the jobs posted; what they made but nobody took is dropped there, with its context.
        ~GpuUploader();

        // Runs `job` on the upload thread; what it returns runs on the UI thread afterwards.
        void post(Job job);

        // Jobs posted and not yet taken by the UI thread (for the checks).
        int pending() const;

      private:
        void run();

        void takeDone();

        Glib::RefPtr<Gdk::GLContext> context;
        Glib::Dispatcher dispatcher;
        mutable std::mutex mutex;
        std::condition_variable wake;
        std::deque<Job> jobs;
        std::deque<std::function<void()>> done;
        int unfinished = 0;
        bool stopping = false;
        std::thread thread;
    };
}
