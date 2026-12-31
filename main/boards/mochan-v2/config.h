#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// Wall-E AI (Huy Vector) on Seeed XIAO ESP32-S3 Sense.
// Pin map read from the author's wiring diagram and cross-checked
// against the stock v2.4.0 firmware (board type "mochan-v2").
// XIAO pads: D0=GPIO1 D1=GPIO2 D2=GPIO3 D3=GPIO4 D4=GPIO5 D5=GPIO6
//            D6=GPIO43 D7=GPIO44 D8=GPIO7 D9=GPIO8 D10=GPIO9

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// MAX98357A amplifier (I2S out): DIN=D4, BCLK=D5, LRC=D6
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_5
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_6
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_43
// Onboard PDM microphone on the Sense expansion board
#define AUDIO_PDM_MIC_GPIO_CLK  GPIO_NUM_42
#define AUDIO_PDM_MIC_GPIO_DATA GPIO_NUM_41

#define BUILTIN_LED_GPIO        GPIO_NUM_21
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define TOUCH_BUTTON_GPIO       GPIO_NUM_NC
#define VOLUME_UP_BUTTON_GPIO   GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC

// OV3660 camera on the Sense expansion board (fixed B2B routing)
#define CAMERA_PIN_D0    GPIO_NUM_15
#define CAMERA_PIN_D1    GPIO_NUM_17
#define CAMERA_PIN_D2    GPIO_NUM_18
#define CAMERA_PIN_D3    GPIO_NUM_16
#define CAMERA_PIN_D4    GPIO_NUM_14
#define CAMERA_PIN_D5    GPIO_NUM_12
#define CAMERA_PIN_D6    GPIO_NUM_11
#define CAMERA_PIN_D7    GPIO_NUM_48
#define CAMERA_PIN_XCLK  GPIO_NUM_10
#define CAMERA_PIN_PCLK  GPIO_NUM_13
#define CAMERA_PIN_VSYNC GPIO_NUM_38
#define CAMERA_PIN_HREF  GPIO_NUM_47
#define CAMERA_PIN_SIOC  GPIO_NUM_39
#define CAMERA_PIN_SIOD  GPIO_NUM_40
#define CAMERA_PIN_PWDN  GPIO_NUM_NC
#define CAMERA_PIN_RESET GPIO_NUM_NC
#define XCLK_FREQ_HZ     20000000

// 1.54" ST7789 240x240 SPI display: SCL=D10, SDA=D9, RST=D8, DC=D7,
// CS is tied to GND on the module wiring, backlight tied to 3V3.
#define DISPLAY_MOSI_PIN GPIO_NUM_8
#define DISPLAY_CLK_PIN  GPIO_NUM_9
#define DISPLAY_DC_PIN   GPIO_NUM_44
#define DISPLAY_RST_PIN  GPIO_NUM_7
#define DISPLAY_CS_PIN   GPIO_NUM_NC
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC

#define LCD_TYPE_ST7789_SERIAL
#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false
#define DISPLAY_INVERT_COLOR true
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_RGB
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false
#define DISPLAY_SPI_MODE 3

// Mini L298N dual DC motor driver: IN1=D3, IN2=D2, IN3=D1, IN4=D0.
// Per user test 2026-12-31: motor B (IN3/IN4) is the right track,
// motor A (IN1/IN2) the left track.
#define MOTOR_RIGHT_IN1_GPIO GPIO_NUM_2
#define MOTOR_RIGHT_IN2_GPIO GPIO_NUM_1
#define MOTOR_LEFT_IN1_GPIO  GPIO_NUM_4
#define MOTOR_LEFT_IN2_GPIO  GPIO_NUM_3

#endif  // _BOARD_CONFIG_H_
