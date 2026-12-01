#pragma once

#include "math_functions.h"
#include <filesystem>
#include <memory>
#include <vector>

struct traffic_vehicle_state {
    bool active;
    vec3f position;
    float heading, pitch, speed, acceleration, turn_rate;
};

struct traffic_signal_head {
    float x, z, yaw;
};

struct traffic_connector {
    float ax, az, bx, bz;
};

struct traffic_snapshot {
    std::vector<traffic_vehicle_state> cars;
    std::vector<bool> green_heads;
    bool finished;
};

// Owns the Python interpreter and all references into the simulation.
class traffic_connection {
public:
    traffic_connection(const std::filesystem::path& root, int count, int seed, float start_delay);
    ~traffic_connection();
    traffic_connection(const traffic_connection&) = delete;
    traffic_connection& operator=(const traffic_connection&) = delete;

    traffic_snapshot advance(int steps) const;
    float timestep() const { return timestep_; }
    const std::vector<traffic_signal_head>& heads() const { return heads_; }
    const std::vector<traffic_connector>& connectors() const { return connectors_; }

private:
    struct python_state;
    std::unique_ptr<python_state> python_;
    float timestep_{};
    std::vector<traffic_signal_head> heads_;
    std::vector<traffic_connector> connectors_;
};

