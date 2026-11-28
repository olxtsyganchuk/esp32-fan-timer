#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"

// Піни підключення
#define RELAY_GPIO      GPIO_NUM_2   // реле (база транзистора)
#define LED_WORK_GPIO   GPIO_NUM_5   // червоний LED: вентилятор працює
#define LED_WAIT_GPIO   GPIO_NUM_6   // зелений LED: очікування

// 1 = тест (12 с очікування / 3 с робота), 0 = робочий режим (45 хв / 15 хв)
#define TEST_MODE 1

#if TEST_MODE
    #define WAIT_TIME_US (12ULL * 1000000ULL)
    #define WORK_TIME_US (3ULL  * 1000000ULL)
#else
    #define WAIT_TIME_US (45ULL * 60ULL * 1000000ULL)
    #define WORK_TIME_US (15ULL * 60ULL * 1000000ULL)
#endif

static const char *TAG = "FAN_TIMER";

static esp_timer_handle_t fan_timer = nullptr;
static bool is_fan_running = false;   // true = вентилятор зараз працює


// ---------- Увімкнути вентилятор і запустити таймер на час роботи ----------
static void fan_on(void)
{
    is_fan_running = true;

    gpio_set_level(RELAY_GPIO, 1);      // реле увімкнено
    gpio_set_level(LED_WORK_GPIO, 1);   // червоний горить
    gpio_set_level(LED_WAIT_GPIO, 0);   // зелений не горить

    ESP_LOGI(TAG, "Fan ON -> Working...");

    // Через WORK_TIME_US таймер викличе fan_timer_callback
    ESP_ERROR_CHECK(esp_timer_start_once(fan_timer, WORK_TIME_US));
}


// ---------- Вимкнути вентилятор і запустити таймер на час очікування ----------
static void fan_off(void)
{
    is_fan_running = false;

    gpio_set_level(RELAY_GPIO, 0);      // реле вимкнено
    gpio_set_level(LED_WORK_GPIO, 0);   // червоний не горить
    gpio_set_level(LED_WAIT_GPIO, 1);   // зелений горить

    ESP_LOGI(TAG, "Fan OFF -> Waiting...");

    // Через WAIT_TIME_US таймер викличе fan_timer_callback
    ESP_ERROR_CHECK(esp_timer_start_once(fan_timer, WAIT_TIME_US));
}


// ---------- Ця функція викликається самою системою, коли таймер спрацював ----------
static void fan_timer_callback(void *arg)
{
    if (is_fan_running == true)
    {
        // Вентилятор працював і час вийшов -> вимикаємо
        fan_off();
    }
    else
    {
        // Вентилятор чекав і час вийшов -> вмикаємо
        fan_on();
    }
}


// ---------- Точка входу ----------
extern "C" void app_main(void)
{
    // 1. Налаштовуємо кожен пін як вихід
    gpio_reset_pin(RELAY_GPIO);
    gpio_set_direction(RELAY_GPIO, GPIO_MODE_OUTPUT);

    gpio_reset_pin(LED_WORK_GPIO);
    gpio_set_direction(LED_WORK_GPIO, GPIO_MODE_OUTPUT);

    gpio_reset_pin(LED_WAIT_GPIO);
    gpio_set_direction(LED_WAIT_GPIO, GPIO_MODE_OUTPUT);

    // 2. Створюємо таймер (поки не запускаємо)
    esp_timer_create_args_t timer_args = {};
    timer_args.callback = &fan_timer_callback;
    timer_args.name = "exhaust_fan_timer";
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &fan_timer));

    // 3. Невелика пауза, щоб монітор встиг підключитись і показати лог
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "System started");

    // 4. Стартовий режим. Оберіть ОДИН рядок:
    fan_off();    // починаємо з очікування
    // fan_on();  // або починаємо одразу з обдуву

    // 5. Програма не повинна закінчуватись, тому просто спимо
    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}