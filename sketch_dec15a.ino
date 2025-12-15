#include <avr/interrupt.h>

const uint8_t TRIG_PIN = 9;   // TRIG -> D9
const uint8_t ECHO_PIN = 8;   // ECHO -> D8
const uint8_t LED_PIN  = 13;  // LED onboard

volatile enum {
  WAITING_FOR_RISING,
  WAITING_FOR_FALLING,
  MEASUREMENT_COMPLETE
} echo_state = WAITING_FOR_RISING;

volatile uint16_t start_time = 0;
volatile uint16_t end_time   = 0;
volatile bool measurement_ready = false;

static inline void send_trigger() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
}

void setup() {
  Serial.begin(9600);
  Serial.println("HELLO FROM ARDUINO");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  // Timer1: prescaler = 8 => tick = 0.5us (on 16MHz Uno)
  TCCR1A = 0;
  TCCR1B = (1 << CS11);
  TCNT1  = 0;

  // Pin Change Interrupt for D8 (PB0 / PCINT0)
  PCICR  |= (1 << PCIE0);
  PCMSK0 |= (1 << PCINT0);

  sei(); // enable global interrupts

  Serial.println("Non-blocking Ultrasonic Ready");
}

ISR(PCINT0_vect) {
  uint8_t echo_val = (PINB & (1 << PB0)) ? HIGH : LOW;

  switch (echo_state) {
    case WAITING_FOR_RISING:
      if (echo_val == HIGH) {
        start_time = TCNT1;
        echo_state = WAITING_FOR_FALLING;
      }
      break;

    case WAITING_FOR_FALLING:
      if (echo_val == LOW) {
        end_time = TCNT1;
        measurement_ready = true;
        echo_state = MEASUREMENT_COMPLETE;
      }
      break;

    default:
      break;
  }
}

void loop() {
  static unsigned long last_trigger = 0;
  static unsigned long last_blink   = 0;

  // Send trigger every 100ms
  if (millis() - last_trigger >= 100) {
    echo_state = WAITING_FOR_RISING;
    send_trigger();
    last_trigger = millis();
  }

  // Blink LED fast to prove system is responsive
  if (millis() - last_blink >= 100) {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    last_blink = millis();
  }

  // Process measurement when ready
  if (measurement_ready) {
    uint16_t duration_ticks;

    if (end_time >= start_time) duration_ticks = end_time - start_time;
    else duration_ticks = (uint16_t)(65535 - start_time) + end_time;

    float duration_us = duration_ticks * 0.5f;       // tick=0.5us
    float distance_cm = (duration_us * 0.0343f) / 2; // speed of sound, round trip

    Serial.print("Distance: ");
    Serial.print(distance_cm);
    Serial.println(" cm");

    measurement_ready = false;
  }
}
