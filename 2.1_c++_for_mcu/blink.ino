#include <Arduino.h>

enum class LedState {
  ON,
  OFF
};

enum class LedMode {
  ON_PUSH,
  ON_INTERVAL
};

constexpr static uint8_t  LED_PIN           = 4;
constexpr static uint8_t  BUTTON_PIN        = 5;

constexpr static uint16_t LED_INTERVAL_MS   = 200;
constexpr static uint16_t SPLIT_INTERVAL_MS = 1000;
constexpr static uint8_t  DEBOUNCE_MS       = 200;

volatile static LedState led_state;

class Led {
  public:
    void init() {
      led_state = LedState::OFF;
    };

    void set(LedState state) {
      led_state = state;
    };
};

struct Config {
  uint16_t toggle_interval;
  uint16_t split_interval;
  uint8_t  debounce_interval;
  LedMode  mode;
};

static volatile uint64_t prev_time_ms;
static volatile uint16_t iter_count{0};
static volatile uint64_t total_time_ms{0};
static volatile bool button{false};
static volatile uint32_t last_interrupt_ms{0};
static constexpr Config config{LED_INTERVAL_MS, SPLIT_INTERVAL_MS, DEBOUNCE_MS, LedMode::ON_PUSH};

LedState toggle_led_state(LedState prev_led_state) {
  digitalWrite(LED_PIN, prev_led_state == LedState::ON ? LOW : HIGH);
  return prev_led_state == LedState::ON ? LedState::OFF : LedState::ON;
}

double get_average_time(uint64_t total_time, uint16_t count) {
  return count == 0 ? 0 : static_cast<double>(total_time) / count;
}

void button_isr() {
  last_interrupt_ms = millis();
  button = !button;
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);
  Serial.begin(115200);

  if (config.mode == LedMode::ON_PUSH) {
    attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), button_isr, FALLING);
  }

  prev_time_ms = millis();
  Led led;
  led.init();
}

void loop() {
  const uint64_t current_time_ms = millis();

  switch (config.mode) {
    case LedMode::ON_INTERVAL: {
      const uint16_t current_interval = current_time_ms - prev_time_ms;

      if (++iter_count == config.split_interval) {
        const double avg_time = get_average_time(total_time_ms, iter_count);
        iter_count = 0;
        total_time_ms = 0;

        Serial.print("Average iteration time: ");
        Serial.println(avg_time);
      } else {
        total_time_ms += current_interval;
        
        Serial.print("Iteration time: ");
        Serial.println(current_interval);
      }
      
      if (current_interval >= config.toggle_interval) {
        led_state = toggle_led_state(led_state);
        prev_time_ms = current_time_ms;
      }
  
      break;
    }

    case LedMode::ON_PUSH: {
      if ((current_time_ms - last_interrupt_ms) >= config.debounce_interval) {
        noInterrupts();
        
        if (button && led_state == LedState::OFF) {
          digitalWrite(LED_PIN, HIGH);
          led_state = LedState::ON;
        } else if (!button && led_state == LedState::ON) {
          digitalWrite(LED_PIN, LOW);
          led_state = LedState::OFF;
        }

        interrupts();
        last_interrupt_ms = current_time_ms;
      }
     
      break;
    }

    default: {
      Serial.print("Led Mode not implemented: ");
      Serial.println(static_cast<int>(config.mode));
      break;
    }
  }
}
