#include "library.hpp"
#include "../art/actors.hpp"

namespace wp {

std::string actorKey(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, unsigned lod) {
    return "A" + std::to_string(int(g)) + "/" + std::to_string(model) + "/" + std::to_string(int(s)) + "/" + std::to_string(variant) + "/" + std::to_string(bodyModel) +
           (lod ? "/L" + std::to_string(lod) : "");
}

Library::Library(Gpu& g) : gpu(g) {
    unsigned n = std::max(2u, std::thread::hardware_concurrency() > 2 ? std::thread::hardware_concurrency() - 2 : 2u);
    n = std::min(n, 8u);
    for (unsigned i = 0; i < n; i++) workers.emplace_back([this] {
#ifdef _WIN32
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
        for (;;) {
            std::shared_ptr<Entry> e;
            {
                std::unique_lock<std::mutex> l(lock);
                cv.wait(l, [&] { return quit || !work.empty(); });
                if (quit) return;
                e = work.front(); work.pop_front();
            }
            run(*e); queued--;
        }
    });
}

Library::~Library() {
    { std::lock_guard<std::mutex> l(lock); quit = true; }
    cv.notify_all();
    for (auto& t : workers) t.join();
    for (auto& [k, e] : entries) {
        if (e->future.valid() && e->future.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            if (auto* m = e->future.get()) { m->release(); delete m; }
        }
    }
}

void Library::run(Entry& e) {
    bool expected = false;
    if (!e.started.compare_exchange_strong(expected, true)) return;
    try {
        MeshData d = e.build();
        GpuMesh* m = nullptr;
        if (!d.v.empty()) { m = new GpuMesh(); m->upload(gpu, d); }
        e.promise.set_value(m);
    } catch (...) { e.promise.set_exception(std::current_exception()); }
}

std::shared_ptr<Library::Entry> Library::find(const std::string& key, std::function<MeshData()> build, bool async) {
    std::shared_ptr<Entry> e;
    {
        std::lock_guard<std::mutex> l(lock);
        auto it = entries.find(key);
        if (it != entries.end()) return it->second;
        e = std::make_shared<Entry>(); e->build = std::move(build); e->future = e->promise.get_future().share();
        entries[key] = e;
        if (async) { work.push_back(e); queued++; }
    }
    if (async) cv.notify_one();
    return e;
}

const GpuMesh* Library::get(const std::shared_ptr<Entry>& e) {
    run(*e);  // steals the job if nobody started it yet
    return e->future.get();
}

const GpuMesh* Library::actor(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, unsigned lod) {
    return get(find(actorKey(g, model, s, variant, bodyModel, lod), [=] { return buildActorMesh(g, model, s, variant, bodyModel, lod); }, false));
}
const GpuMesh* Library::mesh(const std::string& key, Style s, std::function<MeshData(Style)> build) {
    return get(find("M" + key + "/" + std::to_string(int(s)), [=] { return build(s); }, false));
}
void Library::prewarmActor(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, unsigned lod) {
    find(actorKey(g, model, s, variant, bodyModel, lod), [=] { return buildActorMesh(g, model, s, variant, bodyModel, lod); }, true);
}
void Library::prewarmMesh(const std::string& key, Style s, std::function<MeshData(Style)> build) {
    find("M" + key + "/" + std::to_string(int(s)), [=] { return build(s); }, true);
}

} // namespace wp
