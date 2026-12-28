#pragma once

enum gpio_num_t { GPIO_NUM_4 = 4, GPIO_NUM_5 = 5 };
enum gpio_mode_t { GPIO_MODE_OUTPUT = 2 };

int gpio_set_level(gpio_num_t pin, unsigned int level);
int gpio_set_direction(gpio_num_t pin, gpio_mode_t mode);
