#ifndef _MOCHAN_MOTOR_CONTROLLER_H_
#define _MOCHAN_MOTOR_CONTROLLER_H_

#include <cstdint>
#include <mutex>
#include <string>

#include <driver/gpio.h>
#include <esp_timer.h>

// Dual DC motor control for the Mini L298N driver on Wall-E (mochan-v2).
// Reproduces the stock firmware behaviour: every non-zero command runs
// at 100% power for a bounded duration, then the motors stop.
class MotorController {
public:
    MotorController(gpio_num_t right_in1, gpio_num_t right_in2,
                    gpio_num_t left_in1, gpio_num_t left_in2);
    ~MotorController();

    void RegisterMcpTools();
    void Stop();

private:
    struct Motor {
        gpio_num_t in1;
        gpio_num_t in2;
        int direction = 0;  // -1 backward, 0 stopped, 1 forward
    };

    void ConfigureGpio();
    void RunMotor(Motor& motor, int direction);
    void Drive(int left_direction, int right_direction, int duration_ms);
    std::string StatusJson();

    Motor right_;
    Motor left_;
    esp_timer_handle_t stop_timer_ = nullptr;
    std::mutex mutex_;
};

#endif  // _MOCHAN_MOTOR_CONTROLLER_H_
