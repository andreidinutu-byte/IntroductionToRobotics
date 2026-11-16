#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG = "ELEVATOR";

constexpr gpio_num_t BTN_F1 = GPIO_NUM_13;
constexpr gpio_num_t BTN_F2 = GPIO_NUM_14;
constexpr gpio_num_t BTN_F3 = GPIO_NUM_32;

constexpr gpio_num_t LED_F1 = GPIO_NUM_16;
constexpr gpio_num_t LED_F2 = GPIO_NUM_17;
constexpr gpio_num_t LED_F3 = GPIO_NUM_5;

constexpr gpio_num_t LED_MOVING = GPIO_NUM_15;

constexpr gpio_num_t RGB_R = GPIO_NUM_4;
constexpr gpio_num_t RGB_G = GPIO_NUM_2;
constexpr gpio_num_t RGB_B = GPIO_NUM_21;

constexpr gpio_num_t SHIFT_DATA = GPIO_NUM_23;
constexpr gpio_num_t SHIFT_CLOCK = GPIO_NUM_18;
constexpr gpio_num_t SHIFT_LATCH = GPIO_NUM_22;
constexpr gpio_num_t DIGIT_1 = GPIO_NUM_25;

constexpr gpio_num_t BUZZER_PIN = GPIO_NUM_19;
constexpr ledc_timer_t BUZZER_TIMER = LEDC_TIMER_1;
constexpr ledc_channel_t BUZZER_CHANNEL = LEDC_CHANNEL_3;

enum class ElevatorState : uint8_t {
    DOORS_OPEN,
    DOORS_CLOSING,
    MOVING,
    ARRIVING
};

ElevatorState currentState = ElevatorState::DOORS_OPEN;
uint8_t currentFloor = 1;
uint8_t targetFloor = 1;

#define QUEUE_SIZE 10
uint8_t requestQueue[QUEUE_SIZE];
uint8_t queueHead = 0;
uint8_t queueTail = 0;

SemaphoreHandle_t queueMutex;

void addRequest(uint8_t floor) {
    if (floor == currentFloor && currentState == ElevatorState::DOORS_OPEN) {
        return; 
    }
    
    if (xSemaphoreTake(queueMutex, portMAX_DELAY)) {
        bool exists = false;
        for (int i = queueHead; i != queueTail; i = (i + 1) % QUEUE_SIZE) {
            if (requestQueue[i] == floor) {
                exists = true;
                break;
            }
        }
        
        if (!exists) {
            requestQueue[queueTail] = floor;
            queueTail = (queueTail + 1) % QUEUE_SIZE;
            ESP_LOGI(TAG, "[Core %d] Etaj %d adaugat in coada.", xPortGetCoreID(), floor);
        }
        
        xSemaphoreGive(queueMutex);
    }
}

bool hasRequests() {
    bool has = false;
    if (xSemaphoreTake(queueMutex, portMAX_DELAY)) {
        has = (queueHead != queueTail);
        xSemaphoreGive(queueMutex);
    }
    return has;
}

uint8_t getNextRequest() {
    uint8_t floor = 0;
    if (xSemaphoreTake(queueMutex, portMAX_DELAY)) {
        if (queueHead != queueTail) {
            floor = requestQueue[queueHead];
            queueHead = (queueHead + 1) % QUEUE_SIZE;
        }
        xSemaphoreGive(queueMutex);
    }
    return floor;
}

const uint8_t digitMap[4] = {0x3F, 0x06, 0x5B, 0x4F}; 

void updateDisplay(uint8_t floor) {
    if (floor < 1 || floor > 3) return;
    
    uint8_t pattern = digitMap[floor];
    
    gpio_set_level(SHIFT_LATCH, 0);
    for (int i = 0; i <= 7; i++) {
        gpio_set_level(SHIFT_CLOCK, 0);
        gpio_set_level(SHIFT_DATA, (pattern >> i) & 0x01);
        gpio_set_level(SHIFT_CLOCK, 1);
    }
    gpio_set_level(SHIFT_LATCH, 1);
}

void setRGB(uint8_t r, uint8_t g, uint8_t b) {
    gpio_set_level(RGB_R, r);
    gpio_set_level(RGB_G, g);
    gpio_set_level(RGB_B, b);
}

void init_buzzer() {
    ledc_timer_config_t timer_config = {};
    timer_config.speed_mode = LEDC_LOW_SPEED_MODE;
    timer_config.timer_num = BUZZER_TIMER;
    timer_config.duty_resolution = LEDC_TIMER_10_BIT;
    timer_config.freq_hz = 1000;
    timer_config.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer_config));

    ledc_channel_config_t channel_config = {};
    channel_config.gpio_num = BUZZER_PIN;
    channel_config.speed_mode = LEDC_LOW_SPEED_MODE;
    channel_config.channel = BUZZER_CHANNEL;
    channel_config.timer_sel = BUZZER_TIMER;
    channel_config.duty = 0;
    channel_config.hpoint = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&channel_config));
}

void playTone(uint32_t freq, uint32_t duration_ms) {
    ledc_set_freq(LEDC_LOW_SPEED_MODE, BUZZER_TIMER, freq);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 512); 
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
    
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

void init_hardware() {
    gpio_config_t out_conf = {};
    out_conf.pin_bit_mask = (1ULL << LED_F1) | (1ULL << LED_F2) | (1ULL << LED_F3) | 
                            (1ULL << LED_MOVING) | (1ULL << SHIFT_DATA) | 
                            (1ULL << SHIFT_CLOCK) | (1ULL << SHIFT_LATCH) | (1ULL << DIGIT_1) |
                            (1ULL << RGB_R) | (1ULL << RGB_G) | (1ULL << RGB_B);
    out_conf.mode = GPIO_MODE_OUTPUT;
    out_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    out_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    out_conf.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&out_conf));

    gpio_config_t in_conf = {};
    in_conf.pin_bit_mask = (1ULL << BTN_F1) | (1ULL << BTN_F2) | (1ULL << BTN_F3);
    in_conf.mode = GPIO_MODE_INPUT;
    in_conf.pull_up_en = GPIO_PULLUP_ENABLE; 
    in_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    in_conf.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&in_conf));

    gpio_set_level(LED_F1, 0);
    gpio_set_level(LED_F2, 0);
    gpio_set_level(LED_F3, 0);
    gpio_set_level(LED_MOVING, 0);
    gpio_set_level(DIGIT_1, 0); 
    
    setRGB(0, 0, 0);

    init_buzzer();
    updateDisplay(currentFloor);
}

void inputTask(void *parameter) {
    TickType_t lastPressTicks[3] = {0, 0, 0};
    TickType_t debounceTicks = pdMS_TO_TICKS(50);

    while (true) {
        TickType_t now = xTaskGetTickCount();

        if (gpio_get_level(BTN_F1) == 0) {
            if ((now - lastPressTicks[0]) >= debounceTicks) {
                addRequest(1);
                if (!(currentFloor == 1 && currentState == ElevatorState::DOORS_OPEN)) {
                    gpio_set_level(LED_F1, 1);
                }
                lastPressTicks[0] = now;
            }
        }
        
        if (gpio_get_level(BTN_F2) == 0) {
            if ((now - lastPressTicks[1]) >= debounceTicks) {
                addRequest(2);
                if (!(currentFloor == 2 && currentState == ElevatorState::DOORS_OPEN)) {
                    gpio_set_level(LED_F2, 1);
                }
                lastPressTicks[1] = now;
            }
        }
        
        if (gpio_get_level(BTN_F3) == 0) {
            if ((now - lastPressTicks[2]) >= debounceTicks) {
                addRequest(3);
                if (!(currentFloor == 3 && currentState == ElevatorState::DOORS_OPEN)) {
                    gpio_set_level(LED_F3, 1);
                }
                lastPressTicks[2] = now;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void elevatorTask(void *parameter) {
    while (true) {
        switch (currentState) {
            case ElevatorState::DOORS_OPEN:
                setRGB(0, 1, 0);
                if (hasRequests()) {
                    targetFloor = getNextRequest();
                    if (targetFloor != currentFloor) {
                        ESP_LOGI(TAG, "[Core %d] ELEVATOR: State: DOORS_CLOSING", xPortGetCoreID());
                        ESP_LOGI(TAG, "[Core %d] ELEVATOR: Destination: Floor %d", xPortGetCoreID(), targetFloor);
                        currentState = ElevatorState::DOORS_CLOSING;
                    } else {
                        if (currentFloor == 1) gpio_set_level(LED_F1, 0);
                        if (currentFloor == 2) gpio_set_level(LED_F2, 0);
                        if (currentFloor == 3) gpio_set_level(LED_F3, 0);
                    }
                }
                break;

            case ElevatorState::DOORS_CLOSING:
                setRGB(1, 0, 0);
                
                for(int i = 0; i < 3; i++) {
                    playTone(800, 150);
                    vTaskDelay(pdMS_TO_TICKS(150));
                }
                
                ESP_LOGI(TAG, "[Core %d] ELEVATOR: Doors closed", xPortGetCoreID());
                playTone(400, 150); 
                vTaskDelay(pdMS_TO_TICKS(500)); 
                
                ESP_LOGI(TAG, "[Core %d] ELEVATOR: State: MOVING", xPortGetCoreID());
                currentState = ElevatorState::MOVING;
                break;

            case ElevatorState::MOVING:
                while (currentFloor != targetFloor) {
                    for (int i = 0; i < 4; i++) { 
                        gpio_set_level(LED_MOVING, 1);
                        playTone(300, 30); 
                        vTaskDelay(pdMS_TO_TICKS(220));
                        gpio_set_level(LED_MOVING, 0);
                        vTaskDelay(pdMS_TO_TICKS(250));
                    }
                    
                    if (targetFloor > currentFloor) {
                        currentFloor++;
                    } else {
                        currentFloor--;
                    }
                    
                    updateDisplay(currentFloor);
                    ESP_LOGI(TAG, "[Core %d] ELEVATOR: Reached Floor %d", xPortGetCoreID(), currentFloor);
                }
                
                ESP_LOGI(TAG, "[Core %d] ELEVATOR: Arrived at Floor %d", xPortGetCoreID(), currentFloor);
                currentState = ElevatorState::ARRIVING;
                break;

            case ElevatorState::ARRIVING:
                setRGB(0, 0, 1);
                
                playTone(1200, 400); 
                playTone(900, 600); 
                
                if (currentFloor == 1) gpio_set_level(LED_F1, 0);
                if (currentFloor == 2) gpio_set_level(LED_F2, 0);
                if (currentFloor == 3) gpio_set_level(LED_F3, 0);
                
                playTone(1000, 100);
                playTone(1300, 100);
                playTone(1600, 200);
                
                vTaskDelay(pdMS_TO_TICKS(1000)); 
                
                ESP_LOGI(TAG, "[Core %d] ELEVATOR: State: DOORS_OPEN", xPortGetCoreID());
                currentState = ElevatorState::DOORS_OPEN;
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

extern "C" void app_main(void) {
    queueMutex = xSemaphoreCreateMutex();
    
    init_hardware();

    ESP_LOGI(TAG, "[Core %d] ELEVATOR: Initialized at Floor 1", xPortGetCoreID());

    xTaskCreatePinnedToCore(inputTask, "Input_Task", 4096, nullptr, 2, nullptr, 0);
    
    xTaskCreatePinnedToCore(elevatorTask, "Elevator_Task", 4096, nullptr, 2, nullptr, 1);
}