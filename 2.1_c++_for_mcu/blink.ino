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

class Led {
  public:
    LedState state;
    uint8_t pin;

    void init(uint8_t led_pin, LedState initial_state) {
      pin = led_pin;
      state = initial_state;
      pinMode(pin, OUTPUT);
      digitalWrite(pin, state == LedState::OFF ? LOW : HIGH);
    };

    void set(LedState new_state) {
      state = new_state;
      digitalWrite(pin, state == LedState::OFF ? LOW : HIGH);
    };
    
    void toggle() {
      digitalWrite(pin, state == LedState::ON ? LOW : HIGH);
      state = (state == LedState::ON ? LedState::OFF : LedState::ON);
    };
};

struct Config {
  uint16_t toggle_interval;
  uint16_t split_interval;
  uint8_t  debounce_interval;
  LedMode  mode;
};

static volatile uint32_t prev_time_ms;
static volatile uint16_t iter_count{0};
static volatile uint64_t total_time_ms{0};
static volatile bool button{false};
static volatile uint32_t last_interrupt_ms{0};
static constexpr Config config{LED_INTERVAL_MS, SPLIT_INTERVAL_MS, DEBOUNCE_MS, LedMode::ON_PUSH};
static Led led;

double get_average_time(uint64_t total_time, uint16_t count) {
  return count == 0 ? 0 : static_cast<double>(total_time) / count;
}

void button_isr() {
  last_interrupt_ms = millis();
  button = !button;
}

void setup() {
  Serial.begin(115200);

  if (config.mode == LedMode::ON_PUSH) {
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), button_isr, FALLING);
  }

  prev_time_ms = millis();
  led.init(LED_PIN, LedState::OFF);
}

void loop() {
  const uint32_t current_time_ms = millis();

  switch (config.mode) {
    case LedMode::ON_INTERVAL: {
      const uint32_t current_interval = current_time_ms - prev_time_ms;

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
        led.toggle();
        prev_time_ms = current_time_ms;
      }
  
      break;
    }

    case LedMode::ON_PUSH: {
      if ((current_time_ms - last_interrupt_ms) >= config.debounce_interval) {
        noInterrupts();
        
        if (button && led.state == LedState::OFF) {
          led.set(LedState::ON);
        } else if (!button && led.state == LedState::ON) {
          led.set(LedState::OFF);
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
