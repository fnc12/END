#include "render/gpu_uploader.h"

#include <epoxy/gl.h>

namespace end_editor::client {

    GpuUploader::GpuUploader(Glib::RefPtr<Gdk::GLContext> context) : context(std::move(context)) {
        this->dispatcher.connect(sigc::mem_fun(*this, &GpuUploader::takeDone));
        this->thread = std::thread([this] {
            this->run();
        });
    }

    GpuUploader::~GpuUploader() {
        {
            const std::lock_guard lock(this->mutex);
            this->stopping = true;
        }
        this->wake.notify_one();
        this->thread.join();
    }

    void GpuUploader::post(Job job) {
        {
            const std::lock_guard lock(this->mutex);
            this->jobs.push_back(std::move(job));
            ++this->unfinished;
        }
        this->wake.notify_one();
    }

    int GpuUploader::pending() const {
        const std::lock_guard lock(this->mutex);
        return this->unfinished;
    }

    void GpuUploader::run() {
        this->context->make_current();
        for (;;) {
            Job job;
            {
                std::unique_lock lock(this->mutex);
                this->wake.wait(lock, [this] {
                    return this->stopping || !this->jobs.empty();
                });
                if (this->jobs.empty()) {
                    break;
                }
                job = std::move(this->jobs.front());
                this->jobs.pop_front();
            }
            auto finish = job();
            // Complete for every context of the display before the view's thread uses it.
            glFinish();
            {
                const std::lock_guard lock(this->mutex);
                if (this->stopping) {
                    // Nobody takes it any more: its GL objects go here, with this context current.
                    finish = {};
                    --this->unfinished;
                    continue;
                }
                this->done.push_back(std::move(finish));
            }
            this->dispatcher.emit();
        }
        // What was made and not taken is dropped while this context is current.
        {
            const std::lock_guard lock(this->mutex);
            this->done.clear();
        }
        Gdk::GLContext::clear_current();
    }

    void GpuUploader::takeDone() {
        std::deque<std::function<void()>> finished;
        {
            const std::lock_guard lock(this->mutex);
            finished.swap(this->done);
            this->unfinished -= int(finished.size());
        }
        for (auto& finish: finished) {
            if (finish) {
                finish();
            }
        }
    }
}
