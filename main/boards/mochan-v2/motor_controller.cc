#include "motor_controller.h"

#include <algorithm>

#include <esp_log.h>

#include "mcp_server.h"

#define TAG "MochanMotor"

namespace {
constexpr int kMaxDurationMs = 5000;
constexpr int kDefaultDurationMs = 1000;

int ClampDuration(int duration_ms) {
    if (duration_ms <= 0) {
        return kDefaultDurationMs;
    }
    return std::min(duration_ms, kMaxDurationMs);
}
}  // namespace

MotorController::MotorController(gpio_num_t right_in1, gpio_num_t right_in2,
                                 gpio_num_t left_in1, gpio_num_t left_in2)
    : right_{right_in1, right_in2, 0},
      left_{left_in1, left_in2, 0} {
    ConfigureGpio();
    esp_timer_create_args_t timer_args = {};
    timer_args.callback = [](void* arg) {
        static_cast<MotorController*>(arg)->Stop();
    };
    timer_args.arg = this;
    timer_args.name = "mochan_motor_stop";
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &stop_timer_));
    Stop();
}

MotorController::~MotorController() {
    if (stop_timer_ != nullptr) {
        esp_timer_stop(stop_timer_);
        esp_timer_delete(stop_timer_);
    }
}

void MotorController::ConfigureGpio() {
    // Plain GPIO drive: commands are always 100% power, so no PWM needed.
    // (LEDC drive left one track dead in the 2026-12-31 user test.)
    for (auto* motor : {&right_, &left_}) {
        for (auto gpio : {motor->in1, motor->in2}) {
            gpio_config_t cfg = {};
            cfg.pin_bit_mask = 1ULL << gpio;
            cfg.mode = GPIO_MODE_OUTPUT;
            cfg.pull_up_en = GPIO_PULLUP_DISABLE;
            cfg.pull_down_en = GPIO_PULLDOWN_ENABLE;
            cfg.intr_type = GPIO_INTR_DISABLE;
            ESP_ERROR_CHECK(gpio_config(&cfg));
            gpio_set_level(gpio, 0);
        }
    }
}

void MotorController::RunMotor(Motor& motor, int direction) {
    motor.direction = direction;
    // 2026-12-31 user test: forward/backward were reversed on the
    // real hardware, so drive the pins inverted.
    gpio_set_level(motor.in1, direction < 0 ? 1 : 0);
    gpio_set_level(motor.in2, direction > 0 ? 1 : 0);
}

void MotorController::Drive(int left_direction, int right_direction,
                            int duration_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    RunMotor(left_, left_direction);
    RunMotor(right_, right_direction);
    esp_timer_stop(stop_timer_);
    if (left_direction != 0 || right_direction != 0) {
        ESP_ERROR_CHECK(
            esp_timer_start_once(stop_timer_, ClampDuration(duration_ms) * 1000));
    }
}

void MotorController::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    RunMotor(left_, 0);
    RunMotor(right_, 0);
}

std::string MotorController::StatusJson() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto name = [](int direction) {
        return direction > 0 ? "forward" : direction < 0 ? "backward" : "stopped";
    };
    return std::string("{\"ok\":true,\"left\":\"") + name(left_.direction) +
           "\",\"right\":\"" + name(right_.direction) + "\"}";
}

void MotorController::RegisterMcpTools() {
    auto& mcp_server = McpServer::GetInstance();

    mcp_server.AddTool(
        "self.wall_e.drive",
        "Move Wall-E's two-wheel base. This robot's name is Wall-E; when speaking "
        "about itself, always call itself Wall-E and never Mochan. direction must "
        "be forward, backward, left, or right; left/right mean turning the whole "
        "robot using both motors. Never use this tool when the user asks for only "
        "one motor; use self.wall_e.run_motor instead. Every non-zero motor "
        "command runs at 100% power. duration_ms is limited for safety.",
        PropertyList({Property("direction", kPropertyTypeString, "forward"),
                      Property("duration_ms", kPropertyTypeInteger,
                               kDefaultDurationMs, 0, kMaxDurationMs)}),
        [this](const PropertyList& properties) -> ReturnValue {
            auto direction = properties["direction"].value<std::string>();
            int duration_ms = properties["duration_ms"].value<int>();
            if (direction == "forward") {
                Drive(1, 1, duration_ms);
            } else if (direction == "backward") {
                Drive(-1, -1, duration_ms);
            } else if (direction == "left") {
                Drive(-1, 1, duration_ms);
            } else if (direction == "right") {
                Drive(1, -1, duration_ms);
            } else {
                return std::string("{\"ok\":false,\"error\":\"Invalid direction. "
                                   "Use forward, backward, left or right.\"}");
            }
            return StatusJson();
        });

    mcp_server.AddTool(
        "self.wall_e.run_motor",
        "Run exactly one of Wall-E's motors while keeping the other motor "
        "stopped. Always use this tool when the user says only the left "
        "motor/wheel or only the right motor/wheel. motor must be left or "
        "right. direction must be forward or backward. Every non-zero motor "
        "command runs at 100% power.",
        PropertyList({Property("motor", kPropertyTypeString, "left"),
                      Property("direction", kPropertyTypeString, "forward"),
                      Property("duration_ms", kPropertyTypeInteger,
                               kDefaultDurationMs, 0, kMaxDurationMs)}),
        [this](const PropertyList& properties) -> ReturnValue {
            auto motor = properties["motor"].value<std::string>();
            auto direction = properties["direction"].value<std::string>();
            int duration_ms = properties["duration_ms"].value<int>();
            int dir = direction == "forward" ? 1 : direction == "backward" ? -1 : 0;
            if (dir == 0) {
                return std::string("{\"ok\":false,\"error\":\"Invalid direction. "
                                   "Use forward or backward.\"}");
            }
            if (motor == "left") {
                Drive(dir, 0, duration_ms);
            } else if (motor == "right") {
                Drive(0, dir, duration_ms);
            } else {
                return std::string(
                    "{\"ok\":false,\"error\":\"Invalid motor. Use left or right.\"}");
            }
            ESP_LOGI(TAG, "Run one motor: motor=%s direction=%s duration=%dms",
                     motor.c_str(), direction.c_str(), ClampDuration(duration_ms));
            return StatusJson();
        });

    mcp_server.AddTool("self.wall_e.stop", "Stop Wall-E's motors immediately.",
                       PropertyList(),
                       [this](const PropertyList&) -> ReturnValue {
                           Stop();
                           return StatusJson();
                       });

    mcp_server.AddTool("self.wall_e.get_status", "Get Wall-E motor status.",
                       PropertyList(),
                       [this](const PropertyList&) -> ReturnValue {
                           return StatusJson();
                       });
}
