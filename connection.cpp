#include "engine_3d.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace connection {

// Resolve CPython through SDL so the engine's build still uses its existing libraries.
class Python {
    SDL_SharedObject* dll = nullptr;
    void* module = nullptr;
    void (*decref)(void*) = nullptr;
    int (*finalize)() = nullptr;
    void* (*call)(void*, const char*, const char*, ...) = nullptr;
    int (*bytes)(void*, char**, std::ptrdiff_t*) = nullptr;

    template<class Signature>
    Signature* symbol(const char* name) {
        auto fn = SDL_LoadFunction(dll, name);
        if (!fn) throw std::runtime_error(SDL_GetError());
        return reinterpret_cast<Signature*>(fn);
    }

public:
    void open() {
        dll = SDL_LoadObject("libpython3.dll");
        if (!dll) throw std::runtime_error("Put the MinGW64 Python runtime on PATH");
        decref = symbol<void(void*)>("Py_DecRef");
        auto initialize = symbol<void()>("Py_Initialize");
        auto shutdown = symbol<int()>("Py_FinalizeEx");
        call = symbol<void*(void*, const char*, const char*, ...)>("PyObject_CallMethod");
        bytes = symbol<int(void*, char**, std::ptrdiff_t*)>("PyBytes_AsStringAndSize");
        auto get_sys = symbol<void*(const char*)>("PySys_GetObject");
        auto string = symbol<void*(const char*)>("PyUnicode_FromString");
        auto insert = symbol<int(void*, std::ptrdiff_t, void*)>("PyList_Insert");
        auto import = symbol<void*(const char*)>("PyImport_ImportModule");
        initialize();
        finalize = shutdown;
        auto root = string(".");
        if (!root) throw std::runtime_error("Could not allocate Python project path");
        const int added = insert(get_sys("path"), 0, root);
        decref(root);
        if (added != 0) throw std::runtime_error("Could not load Python project path");
        module = import("traffic_simulation");
        if (!module) fail("Could not import traffic_simulation.py");
    }

    ~Python() {
        if (module) decref(module);
        if (finalize) finalize();
        if (dll) SDL_UnloadObject(dll);
    }

    void read(const char* method, std::vector<float>& data, std::optional<int> steps = {}) {
        void* result = steps ? call(module, method, "i", *steps) : call(module, method, nullptr);
        if (!result) fail(method);
        char* raw = nullptr;
        std::ptrdiff_t size = 0;
        if (bytes(result, &raw, &size) != 0 || size < 0 || size % sizeof(float)) {
            decref(result);
            fail(method);
        }
        try {
            data.resize(size / sizeof(float));
            if (size) std::memcpy(data.data(), raw, size);
        } catch (...) {
            decref(result);
            throw;
        }
        decref(result);
    }

    [[noreturn]] void fail(const char* message) {
        symbol<void()>("PyErr_Print")();
        throw std::runtime_error(message);
    }
};

constexpr float pi = std::numbers::pi_v<float>;

mat4 rotate_x(float angle) {
    const float quaternion[] = {std::sin(angle / 2), 0, 0, std::cos(angle / 2)};
    return rotate_quaternion(quaternion);
}

struct CarModel {
    model asset;
    std::vector<mat4> local;
    std::vector<bool> wheels, steering;
    float radius = 0, wheelbase = 0;

    void read(const std::filesystem::path& file) {
        asset = load_glb(file.string());
        upload_model(asset);
        model_instance bind;
        bind.bind(asset);
        local.resize(asset.nodes.size());
        wheels.resize(local.size());
        steering.resize(local.size());
        float front = 0, rear = 0;
        for (int i : asset.node_order) {
            const auto& node = asset.nodes[i];
            const auto& world = bind.node_world_matrices[i];
            local[i] = node.parent < 0 ? world :
                mult_ma(inverse_matrix(bind.node_world_matrices[node.parent]), world);
            wheels[i] = node.name.ends_with("_Wheel");
            steering[i] = node.name.ends_with("_Steer");
            if (wheels[i]) {
                radius = std::max(radius, world.m[13]);
                (node.name.starts_with("Front") ? front : rear) = world.m[14];
            }
        }
        wheelbase = std::abs(rear - front);
    }
};

struct Car {
    model_instance object;
    float roll = 0, steer = 0;
    bool active = false;

    void update(const CarModel& model, const float* state, float dt) {
        active = state[0] != 0;
        if (!active) return;
        auto& t = object.world_transform;
        t.position = {state[1], state[2] + .035f, state[3]};
        t.yaw = -pi / 2 - state[4];
        t.update_model_matrix();
        t.model_matrix = mult_ma(t.model_matrix, rotate_x(state[5]));

        const float speed = state[6], acceleration = state[7], turn_rate = state[8];
        if (model.radius > 0)
            roll = std::remainder(roll - std::max(0.f, speed - acceleration * dt / 2) * dt / model.radius, 2 * pi);
        const float target = speed > .05f ?
            std::clamp(-std::atan2(turn_rate * model.wheelbase, speed), -.52f, .52f) : 0;
        steer += std::clamp(target - steer, -3 * dt, 3 * dt);
        const auto spin = rotate_x(roll), yaw = rotate_y(steer);
        for (int i : model.asset.node_order) {
            const int parent = model.asset.nodes[i].parent;
            auto local = model.local[i];
            if (model.wheels[i]) local = mult_ma(local, spin);
            if (model.steering[i]) local = mult_ma(local, yaw);
            object.node_world_matrices[i] = parent < 0 ? local :
                mult_ma(object.node_world_matrices[parent], local);
        }
    }
};

int lens(const model& light, std::string_view name) {
    for (const auto& node : light.nodes)
        if (node.name == name && node.mesh >= 0)
            return light.meshes.at(node.mesh).front().material_index;
    throw std::runtime_error("Missing signal lens");
}

class Scene {
    Python python;
    model map, light, junctions;
    model_instance map_object, junction_object;
    std::vector<CarModel> models;
    std::vector<Car> cars;
    std::vector<model_instance> heads;
    std::vector<float> values;
    int green_lens = -1, red_lens = -1;
    float dt = 0, pending = 0;
    std::array<float, 4> green_off{}, red_off{};
    float distance = 740, yaw = 0, pitch = 1.36f;
    vec3f focus{};

public:
    ~Scene() {
        for (auto& car : models) CleanUp(car.asset);
        CleanUp(light);
        CleanUp(junctions);
        CleanUp(map);
    }

    void load() {
        map = load_glb("assets/maps/streets_layout_corrected.glb");
        for (auto& node : map.nodes)
            if (node.name.starts_with("Traffic light ")) node.active = false;
        upload_model(map);
        map_object.bind(map);
        light = load_glb("assets/traffic_light.glb");
        upload_model(light);
        green_lens = lens(light, "Green");
        red_lens = lens(light, "Red");
        green_off = light.materials.at(green_lens).base_color;
        red_off = light.materials.at(red_lens).base_color;

        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator("assets/cars"))
            if (entry.is_regular_file() && entry.path().extension() == ".glb") files.push_back(entry.path());
        std::ranges::sort(files);
        if (files.empty()) throw std::runtime_error("No car models in assets/cars");
        models.resize(files.size());
        for (std::size_t i = 0; i < files.size(); ++i) models[i].read(files[i]);

        python.open();
        python.read("engine_start", values);
        dt = values.at(0);
        const auto signal_count = static_cast<std::size_t>(values.at(1));
        const auto start = 2 + 3 * signal_count;
        if (!(dt > 0) || values.size() < start || (values.size() - start) % 4)
            throw std::runtime_error("Invalid traffic scene");
        for (std::size_t i = 2; i < start; i += 3) {
            auto& light_object = heads.emplace_back();
            light_object.bind(light);
            light_object.world_transform.position = {values[i], .04f, values[i+1]};
            light_object.world_transform.yaw = values[i+2];
            light_object.world_transform.update_model_matrix();
        }
        junctions.materials.emplace_back().base_color = {.105f, .12f, .14f, 1};
        auto& road = junctions.meshes.emplace_back().emplace_back();
        road.material_index = 0;
        for (std::size_t i = start; i < values.size(); i += 4) {
            const float x = values[i], z = values[i+1], tx = values[i+2], tz = values[i+3];
            const float extent = std::hypot(tx-x, tz-z);
            if (extent <= 0) continue;
            const float sx = (z-tz) * 2.65f / extent, sz = (tx-x) * 2.65f / extent;
            const auto n = static_cast<std::uint32_t>(road.vertices.size());
            road.vertices.insert(road.vertices.end(), {
                {{x+sx, .049f, z+sz}}, {{tx+sx, .049f, tz+sz}},
                {{tx-sx, .049f, tz-sz}}, {{x-sx, .049f, z-sz}},
            });
            road.indices.insert(road.indices.end(), {n, n+1, n+2, n, n+2, n+3});
        }
        auto& node = junctions.nodes.emplace_back();
        node.mesh = 0;
        node.active = true;
        junctions.node_order.push_back(0);
        upload_model(junctions);
        junction_object.bind(junctions);

        python.read("engine_frame", values, 0);
        if (values.size() < heads.size() || (values.size() - heads.size()) % 9)
            throw std::runtime_error("Invalid traffic frame");
        cars.resize((values.size() - heads.size()) / 9);
        for (std::size_t i = 0; i < cars.size(); ++i) cars[i].object.bind(models[i % models.size()].asset);
    }

    void step(float elapsed, float speed) {
        pending += std::min(elapsed, .12f) * speed;
        while (pending >= dt) {
            pending -= dt;
            python.read("engine_frame", values, 1);
            if (values.size() != cars.size() * 9 + heads.size())
                throw std::runtime_error("Traffic frame size changed");
            for (std::size_t i = 0; i < cars.size(); ++i)
                cars[i].update(models[i % models.size()], values.data() + i * 9, dt);
        }
    }

    void wheel(float delta) {
        distance = std::clamp(distance * std::exp(-delta * .18f), 13.f, 1050.f);
    }

    void move_camera(const bool* keys, float elapsed) {
        const float seconds = std::min(elapsed, .05f);
        yaw = normalize_angle(yaw + 1.5f * seconds * (keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]));
        pitch = std::clamp(pitch + 1.2f * seconds * (keys[SDL_SCANCODE_UP] - keys[SDL_SCANCODE_DOWN]),
                           .20f, 1.56f);
        const float forward = float(keys[SDL_SCANCODE_W]) - float(keys[SDL_SCANCODE_S]);
        const float side = float(keys[SDL_SCANCODE_D]) - float(keys[SDL_SCANCODE_A]);
        const float travel = std::max(12.f, distance * .65f) * seconds
                             / std::max(1.f, std::hypot(side, forward));
        focus.x += (side * std::cos(yaw) - forward * std::sin(yaw)) * travel;
        focus.z -= (side * std::sin(yaw) + forward * std::cos(yaw)) * travel;
    }

    void draw(const renderer_resources& renderer, const window_context& window) {
        if (window.window_width <= 0 || window.window_height <= 0) return;
        const vec3f eye = basic_add(focus, {distance * std::sin(yaw) * std::cos(pitch),
                                           distance * std::sin(pitch),
                                           distance * std::cos(yaw) * std::cos(pitch)});
        const auto vp = mult_ma(perspective(.80f, float(window.window_width) / window.window_height, .6f, 1600),
                                look_at(eye, focus, {0,1,0}));
        Draw3D(renderer, map_object, vp);
        Draw3D(renderer, junction_object, vp);
        for (const auto& c : cars) if (c.active) Draw3D(renderer, c.object, vp);
        for (std::size_t i = 0; i < heads.size(); ++i) {
            const bool allowed = values[cars.size() * 9 + i] != 0;
            light.materials[green_lens].base_color = allowed ? std::array<float, 4>{.03f, 4, .1f, 1} : green_off;
            light.materials[red_lens].base_color = allowed ? red_off : std::array<float, 4>{4, .05f, .03f, 1};
            Draw3D(renderer, heads[i], vp);
        }
    }

};

} // namespace connection
