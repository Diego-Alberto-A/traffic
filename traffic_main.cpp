#include "connection.h"
#include "engine_3d.h"

#include <SDL3/SDL_main.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace {
constexpr float pi = std::numbers::pi_v<float>;

struct options {
    int cars = 50, seed = 42, smoke_frames = 0;
    float start_delay = 120;
};

options parse_options(int argc, char** argv) {
    options result;
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        if (++i >= argc) throw std::runtime_error("Missing value for " + std::string(name));
        const std::string value = argv[i];
        if (name == "--cars") result.cars = std::stoi(value);
        else if (name == "--seed") result.seed = std::stoi(value);
        else if (name == "--start-delay") result.start_delay = std::stof(value);
        else if (name == "--smoke-test") result.smoke_frames = std::stoi(value);
        else throw std::runtime_error("Unknown option: " + std::string(name));
    }
    if (result.cars <= 0 || result.smoke_frames < 0 ||
        !std::isfinite(result.start_delay) || result.start_delay < 0)
        throw std::runtime_error("Invalid number of cars, start delay, or frame count");
    return result;
}

mat4 rotate_x(float angle) {
    const float half = angle * 0.5f;
    const float rotation[] = {std::sin(half), 0, 0, std::cos(half)};
    return rotate_quaternion(rotation);
}

enum class rig_part { body, steering, wheel };

struct car_asset {
    model asset;
    std::vector<mat4> bind_locals;
    std::vector<rig_part> parts;
    float radius = 0, wheelbase = 0;

    void setup() {
        model_instance bind;
        bind.bind(asset);
        bind_locals.resize(asset.nodes.size());
        parts.resize(asset.nodes.size(), rig_part::body);
        int wheels = 0, steering_nodes = 0;
        float front = 0, rear = 0;
        for (int index : asset.node_order) {
            const auto& node = asset.nodes[index];
            const auto& world = bind.node_world_matrices[index];
            bind_locals[index] = node.parent < 0 ? world :
                mult_ma(inverse_matrix(bind.node_world_matrices[node.parent]), world);
            if (node.name.ends_with("_Wheel")) {
                parts[index] = rig_part::wheel;
                ++wheels;
                radius = std::max(radius, world.m[13]);
                if (node.name.starts_with("Front")) front = world.m[14];
                else rear = world.m[14];
            } else if (node.name.ends_with("_Steer")) {
                parts[index] = rig_part::steering;
                ++steering_nodes;
            }
        }
        wheelbase = std::abs(front - rear);
        if (wheels != 4 || steering_nodes != 2 || radius <= 0 || wheelbase <= 0)
            throw std::runtime_error("Missing wheel rig in " + asset.model_id);
    }
};

struct car_visual {
    const car_asset* source = nullptr;
    model_instance object;
    float steer = 0, roll = 0;

    void update(const traffic_vehicle_state& state, float dt) {
        if (!state.active) return;
        const float average_speed = std::max(0.0f, state.speed - state.acceleration * dt * 0.5f);
        roll = std::remainder(roll - average_speed * dt / source->radius, 2 * pi);
        constexpr float max_steer = 0.52f;
        const float desired_steer = state.speed > 0.05f ?
            std::clamp(-std::atan2(state.turn_rate * source->wheelbase, state.speed),
                       -max_steer, max_steer) : 0.0f;
        steer += std::clamp(desired_steer - steer, -3.0f * dt, 3.0f * dt);

        auto& transform = object.world_transform;
        transform.position = state.position;
        transform.position.y += 0.035f;
        transform.yaw = -pi / 2 - state.heading; // The supplied cars face local -Z.
        transform.update_model_matrix();
        transform.model_matrix = mult_ma(transform.model_matrix, rotate_x(state.pitch));

        const auto yaw = rotate_y(steer);
        const auto spin = rotate_x(roll);
        for (int index : source->asset.node_order) {
            const auto& node = source->asset.nodes[index];
            auto local = source->bind_locals[index];
            if (source->parts[index] == rig_part::steering) local = mult_ma(local, yaw);
            if (source->parts[index] == rig_part::wheel) local = mult_ma(local, spin);
            object.node_world_matrices[index] = node.parent < 0 ? local :
                mult_ma(object.node_world_matrices[node.parent], local);
        }
    }
};

int lens_material(const model& light, std::string_view name) {
    for (const auto& node : light.nodes)
        if (node.name == name && node.mesh >= 0)
            return light.meshes.at(node.mesh).front().material_index;
    throw std::runtime_error("Missing traffic light lens: " + std::string(name));
}

model junction_mesh(const std::vector<traffic_connector>& connectors) {
    model result;
    result.materials.emplace_back().base_color = {0.105f, 0.12f, 0.14f, 1};
    auto& road = result.meshes.emplace_back().emplace_back();
    road.material_index = 0;
    for (const auto& segment : connectors) {
        const float dx = segment.bx - segment.ax, dz = segment.bz - segment.az;
        const float extent = std::hypot(dx, dz);
        if (extent <= 0.0f) continue;
        const float side_x = -dz * 2.65f / extent, side_z = dx * 2.65f / extent;
        const auto start = static_cast<std::uint32_t>(road.vertices.size());
        road.vertices.insert(road.vertices.end(), {
            {{segment.ax + side_x, 0.049f, segment.az + side_z}},
            {{segment.bx + side_x, 0.049f, segment.bz + side_z}},
            {{segment.bx - side_x, 0.049f, segment.bz - side_z}},
            {{segment.ax - side_x, 0.049f, segment.az - side_z}},
        });
        road.indices.insert(road.indices.end(), {start, start + 1, start + 2, start, start + 2, start + 3});
    }
    auto& node = result.nodes.emplace_back();
    node.mesh = 0;
    node.active = true;
    result.node_order.push_back(0);
    return result;
}

struct resources {
    window_context window{};
    renderer_resources renderer{};
    model map, junctions, light;
    std::vector<car_asset> car_assets;

    ~resources() {
        if (!window.gl_context) return;
        for (auto& car : car_assets) CleanUp(car.asset);
        CleanUp(map);
        CleanUp(junctions);
        CleanUp(light);
        cleanup(renderer, window);
    }
};

struct traffic_camera {
    vec3f focus{0, 0, 0};
    float yaw = 0, pitch = 1.36f, distance = 740;
    int follow = -1;

    void move(const traffic_snapshot& frame) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (keys[SDL_SCANCODE_LEFT]) yaw -= 0.025f;
        if (keys[SDL_SCANCODE_RIGHT]) yaw += 0.025f;
        if (keys[SDL_SCANCODE_UP]) pitch = std::min(1.56f, pitch + 0.02f);
        if (keys[SDL_SCANCODE_DOWN]) pitch = std::max(0.20f, pitch - 0.02f);
        const float side = float(keys[SDL_SCANCODE_D]) - float(keys[SDL_SCANCODE_A]);
        const float forward = float(keys[SDL_SCANCODE_W]) - float(keys[SDL_SCANCODE_S]);
        if (follow >= 0 && frame.cars[follow].active && side == 0 && forward == 0) {
            focus = frame.cars[follow].position;
        } else {
            follow = -1;
            const float speed = distance * 0.013f;
            focus.x += speed * (side * std::cos(yaw) - forward * std::sin(yaw));
            focus.z -= speed * (side * std::sin(yaw) + forward * std::cos(yaw));
        }
    }

    mat4 view_projection(const window_context& window) const {
        const vec3f eye = basic_add(focus, {
            distance * std::sin(yaw) * std::cos(pitch), distance * std::sin(pitch),
            distance * std::cos(yaw) * std::cos(pitch),
        });
        return mult_ma(perspective(0.80f, float(window.window_width) / window.window_height, 0.6f, 1600),
                       look_at(eye, focus, {0, 1, 0}));
    }
};

int run(const options& config) {
    traffic_connection connection(std::filesystem::current_path(), config.cars, config.seed, config.start_delay);
    resources owned;
    auto& [window, renderer, map, junctions, light, car_assets] = owned;
    window = init(1280, 900, "Agent Sim 3D  |  Arrows orbit  |  WASD pan  |  Wheel zoom  |  Tab follow  |  Space pause");
    if (!window.window || !window.gl_context) throw std::runtime_error("Could not initialize the SDL/OpenGL window");
    toggle_3d();
    renderer = createRenderer();

    map = load_glb("assets/maps/streets_layout_corrected.glb");
    for (auto& node : map.nodes)
        if (node.name.starts_with("Traffic light ")) node.active = false;
    junctions = junction_mesh(connection.connectors());
    light = load_glb("assets/traffic_light.glb");
    upload_model(map);
    upload_model(junctions);
    upload_model(light);
    model_instance map_object, junction_object;
    map_object.bind(map);
    junction_object.bind(junctions);
    const int green_lens = lens_material(light, "Green"), red_lens = lens_material(light, "Red");
    const auto green_off = light.materials.at(green_lens).base_color;
    const auto red_off = light.materials.at(red_lens).base_color;
    constexpr std::array<float, 4> green_on{0.03f, 4.0f, 0.10f, 1};
    constexpr std::array<float, 4> red_on{4.0f, 0.05f, 0.03f, 1};
    std::vector<model_instance> heads;
    for (const auto& head : connection.heads()) {
        auto& object = heads.emplace_back();
        object.bind(light);
        object.world_transform.position = {head.x, 0.04f, head.z};
        object.world_transform.yaw = head.yaw;
        object.world_transform.update_model_matrix();
    }

    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator("assets/cars"))
        if (entry.is_regular_file() && entry.path().extension() == ".glb") files.push_back(entry.path());
    std::ranges::sort(files);
    if (files.empty()) throw std::runtime_error("No GLBs in assets/cars");
    car_assets.reserve(files.size());
    for (const auto& path : files) {
        auto& car = car_assets.emplace_back();
        car.asset = load_glb(path.string());
        upload_model(car.asset);
        car.setup();
    }
    std::vector<car_visual> cars(config.cars);
    for (std::size_t i = 0; i < cars.size(); ++i) {
        cars[i].source = &car_assets[i % car_assets.size()];
        cars[i].object.bind(cars[i].source->asset);
    }

    traffic_snapshot frame = connection.advance(0);
    const float dt = connection.timestep();
    auto timing = timing_setup(window, 60);
    traffic_camera camera;
    bool running = true, paused = false;
    int rendered = 0;
    std::vector<bool> seen(cars.size()), green_seen(heads.size()), red_seen(heads.size());
    while (running) {
        timing.starting_frame = SDL_GetTicksNS();
        while (SDL_PollEvent(&window.event)) {
            const auto& event = window.event;
            if (event.type == SDL_EVENT_QUIT) running = false;
            if (event.type == SDL_EVENT_MOUSE_WHEEL)
                camera.distance = std::clamp(camera.distance * std::exp(-event.wheel.y * 0.18f), 13.0f, 1050.0f);
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
            switch (event.key.key) {
                case SDLK_ESCAPE: running = false; break;
                case SDLK_SPACE: paused = !paused; break;
                case SDLK_R: camera = {}; break;
                case SDLK_TAB:
                    do { ++camera.follow; }
                    while (camera.follow < config.cars && !frame.cars[camera.follow].active);
                    if (camera.follow >= config.cars) camera.follow = -1;
                    else if (camera.distance > 100) camera.distance = 65;
                    break;
                default: break;
            }
        }
        if (!running) break;
        update_frame(timing);
        timing.accumulator = config.smoke_frames ? dt : std::min(timing.accumulator, 0.15f);
        if (paused || frame.finished) timing.accumulator = 0;
        while (timing.accumulator >= dt) {
            timing.accumulator -= dt;
            frame = connection.advance(1);
            if (frame.cars.size() != cars.size()) throw std::runtime_error("Traffic agent count changed");
            for (std::size_t i = 0; i < cars.size(); ++i) {
                cars[i].update(frame.cars[i], dt);
                seen[i] = seen[i] || frame.cars[i].active;
            }
            for (std::size_t i = 0; i < heads.size(); ++i) {
                green_seen[i] = green_seen[i] || frame.green_heads[i];
                red_seen[i] = red_seen[i] || !frame.green_heads[i];
            }
        }
        camera.move(frame);
        SDL_GetWindowSizeInPixels(window.window, &window.window_width, &window.window_height);
        if (window.window_width <= 0 || window.window_height <= 0) {
            sync_frame(timing);
            continue;
        }
        glViewport(0, 0, window.window_width, window.window_height);
        glClearColor(0.18f, 0.23f, 0.27f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const mat4 vp = camera.view_projection(window);
        Draw3D(renderer, map_object, vp);
        Draw3D(renderer, junction_object, vp);
        for (std::size_t i = 0; i < cars.size(); ++i)
            if (frame.cars[i].active) Draw3D(renderer, cars[i].object, vp);
        for (std::size_t i = 0; i < heads.size(); ++i) {
            const bool green = frame.green_heads[i];
            light.materials.at(red_lens).base_color = green ? red_off : red_on;
            light.materials.at(green_lens).base_color = green ? green_on : green_off;
            Draw3D(renderer, heads[i], vp);
        }
        if (config.smoke_frames && glGetError() != GL_NO_ERROR)
            throw std::runtime_error("OpenGL error during traffic smoke test");
        SDL_GL_SwapWindow(window.window);
        if (++rendered == config.smoke_frames) break;
        if (!config.smoke_frames) sync_frame(timing);
    }
    if (config.smoke_frames) {
        if (rendered != config.smoke_frames) throw std::runtime_error("Traffic smoke test was interrupted");
        int switched = 0;
        for (std::size_t i = 0; i < heads.size(); ++i)
            if (green_seen[i] && red_seen[i]) ++switched;
        std::cout << "Rendered " << rendered << " frames using " << files.size() << " car GLBs. "
                  << std::count(seen.begin(), seen.end(), true) << " agents entered. "
                  << switched << '/' << heads.size() << " signal heads switched.\n";
    }
    return 0;
}
}

int main(int argc, char** argv) {
    try {
        return run(parse_options(argc, argv));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
