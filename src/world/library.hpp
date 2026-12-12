#pragma once
// Mesh cache for actors and props, per art style. Meshes are built on demand or
// pre-warmed on worker threads (D3D11 buffer creation is free-threaded).
#include "../render/gpu.hpp"
#include "../render/mesh.hpp"
#include "../render/frame.hpp"
#include "../motion/choreo.hpp"
#include <map>
#include <mutex>
#include <future>
#include <thread>
#include <deque>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace wp {

class Library {
public:
    explicit Library(Gpu& g);
    ~Library();
    // Actor mesh (blocks until built; steals the job if a worker has not started it). lod 1: the coarse build for
    // actors seen small (buildActorMesh).
    const GpuMesh* actor(ActorGroup g, unsigned model, Style s, unsigned variant = 0, unsigned bodyModel = 0, unsigned lod = 0);
    // Arbitrary named mesh.
    const GpuMesh* mesh(const std::string& key, Style s, std::function<MeshData(Style)> build);
    // Queue background builds.
    void prewarmActor(ActorGroup g, unsigned model, Style s, unsigned variant = 0, unsigned bodyModel = 0, unsigned lod = 0);
    void prewarmMesh(const std::string& key, Style s, std::function<MeshData(Style)> build);
    size_t pending() const { return queued.load(); }

private:
    struct Entry {
        std::function<MeshData()> build;
        std::atomic<bool> started{false};
        std::promise<GpuMesh*> promise;
        std::shared_future<GpuMesh*> future;
    };
    Gpu& gpu;
    std::mutex lock;
    std::map<std::string, std::shared_ptr<Entry>> entries;
    std::deque<std::shared_ptr<Entry>> work;
    std::condition_variable cv;
    std::vector<std::thread> workers;
    std::atomic<size_t> queued{0};
    bool quit = false;
    std::shared_ptr<Entry> find(const std::string& key, std::function<MeshData()> build, bool async);
    void run(Entry& e);
    const GpuMesh* get(const std::shared_ptr<Entry>& e);
};

std::string actorKey(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, unsigned lod = 0);

} // namespace wp
