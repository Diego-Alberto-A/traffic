#include <Python.h>
#include "connection.h"

#include <stdexcept>
#include <string>

namespace {
struct py_decref {
    void operator()(PyObject* object) const { Py_XDECREF(object); }
};
using py_ref = std::unique_ptr<PyObject, py_decref>;

[[noreturn]] void python_failure(const char* message) {
    if (PyErr_Occurred()) PyErr_Print();
    throw std::runtime_error(message);
}

PyObject* tuple_item(PyObject* tuple, Py_ssize_t size, Py_ssize_t index) {
    if (!PyTuple_Check(tuple) || PyTuple_GET_SIZE(tuple) != size)
        python_failure("Unexpected traffic simulation tuple");
    return PyTuple_GET_ITEM(tuple, index);
}

Py_ssize_t list_size(PyObject* list) {
    if (!PyList_Check(list)) python_failure("Unexpected traffic simulation list");
    return PyList_GET_SIZE(list);
}

float number(PyObject* value) {
    const float result = static_cast<float>(PyFloat_AsDouble(value));
    if (PyErr_Occurred() || !std::isfinite(result))
        python_failure("Invalid number from traffic simulation");
    return result;
}

bool boolean(PyObject* value) {
    if (!PyBool_Check(value)) python_failure("Invalid flag from traffic simulation");
    return value == Py_True;
}
}

struct traffic_connection::python_state {
    ~python_state() {
        scene.reset();
        frame.reset();
        city.reset();
        if (initialized) Py_FinalizeEx();
    }

    bool initialized = false;
    py_ref city, frame, scene;
};

traffic_connection::traffic_connection(const std::filesystem::path& root,
                                       int count, int seed, float start_delay)
    : python_(std::make_unique<python_state>()) {
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.write_bytecode = 0;
    const PyStatus status = Py_InitializeFromConfig(&config);
    const std::string init_error = status.err_msg ? status.err_msg : "CPython initialization failed";
    PyConfig_Clear(&config);
    if (PyStatus_Exception(status)) throw std::runtime_error(init_error);
    python_->initialized = true;

    const auto root_path = root.wstring();
    py_ref path(PyUnicode_FromWideChar(root_path.c_str(), root_path.size()));
    if (!path || PyList_Insert(PySys_GetObject("path"), 0, path.get()) < 0)
        python_failure("Cannot add the project to Python's import path");

    py_ref module(PyImport_ImportModule("traffic_simulation"));
    if (!module) python_failure("Cannot import traffic_simulation.py");
    python_->city.reset(PyObject_CallMethod(module.get(), "create", "iid", count, seed, double(start_delay)));
    python_->frame.reset(PyObject_GetAttrString(module.get(), "frame"));
    python_->scene.reset(PyObject_GetAttrString(module.get(), "scene"));
    if (!python_->city || !python_->frame || !python_->scene)
        python_failure("Cannot start the Python traffic simulation");

    py_ref setup(PyObject_CallOneArg(python_->scene.get(), python_->city.get()));
    if (!setup) python_failure("Cannot read the traffic scene");
    timestep_ = number(tuple_item(setup.get(), 3, 0));
    if (timestep_ <= 0) python_failure("Traffic simulation timestep must be positive");
    PyObject* heads = tuple_item(setup.get(), 3, 1);
    for (Py_ssize_t i = 0, n = list_size(heads); i < n; ++i) {
        PyObject* row = PyList_GET_ITEM(heads, i);
        heads_.push_back({number(tuple_item(row, 3, 0)), number(tuple_item(row, 3, 1)),
                          number(tuple_item(row, 3, 2))});
    }
    PyObject* connectors = tuple_item(setup.get(), 3, 2);
    for (Py_ssize_t i = 0, n = list_size(connectors); i < n; ++i) {
        PyObject* row = PyList_GET_ITEM(connectors, i);
        connectors_.push_back({number(tuple_item(row, 4, 0)), number(tuple_item(row, 4, 1)),
                               number(tuple_item(row, 4, 2)), number(tuple_item(row, 4, 3))});
    }
}

traffic_connection::~traffic_connection() = default;

traffic_snapshot traffic_connection::advance(int steps) const {
    py_ref frame(PyObject_CallFunction(python_->frame.get(), "Oi", python_->city.get(), steps));
    if (!frame) python_failure("Python traffic step failed");

    traffic_snapshot snapshot;
    snapshot.finished = boolean(tuple_item(frame.get(), 3, 2));
    PyObject* cars = tuple_item(frame.get(), 3, 0);
    snapshot.cars.reserve(list_size(cars));
    for (Py_ssize_t i = 0, n = list_size(cars); i < n; ++i) {
        PyObject* row = PyList_GET_ITEM(cars, i);
        snapshot.cars.push_back({
            boolean(tuple_item(row, 9, 0)),
            {number(tuple_item(row, 9, 1)), number(tuple_item(row, 9, 2)), number(tuple_item(row, 9, 3))},
            number(tuple_item(row, 9, 4)), number(tuple_item(row, 9, 5)), number(tuple_item(row, 9, 6)),
            number(tuple_item(row, 9, 7)), number(tuple_item(row, 9, 8)),
        });
    }
    PyObject* heads = tuple_item(frame.get(), 3, 1);
    if (list_size(heads) != static_cast<Py_ssize_t>(heads_.size()))
        python_failure("Traffic signal head count changed");
    snapshot.green_heads.reserve(heads_.size());
    for (Py_ssize_t i = 0; i < static_cast<Py_ssize_t>(heads_.size()); ++i)
        snapshot.green_heads.push_back(boolean(PyList_GET_ITEM(heads, i)));
    return snapshot;
}

