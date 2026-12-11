/*
 * @file Servo.h
 */

/*
 *  © 2026 Ross Scanlon
 */

#ifndef SERVO_H
#define SERVO_H

// If we haven't got a custom config.h, use the example.
#if __has_include ( "config.h")
  #include "config.h"
#else
  #warning config.h not found. Using defaults from config.example.h
  #include "config.example.h"
#endif

#ifndef SERVO_PWM_FREQUENCY
#define SERVO_PWM_FREQUENCY 50
#endif
#ifndef SERVO_PWM_RESOLUTION
#define SERVO_PWM_RESOLUTION 16
#endif
#ifndef SERVO_MIN_PULSE_US
#define SERVO_MIN_PULSE_US 1000
#endif
#ifndef SERVO_MAX_PULSE_US
#define SERVO_MAX_PULSE_US 2000
#endif



class Servo {
public:
  explicit Servo(uint8_t pin) : pin_(pin) {}

  void begin(uint8_t initialAngle) {
    setPosition(initialAngle);
  }

  void setTravelTime(uint32_t travelTimeMs) {
    travelTimeMs_ = travelTimeMs;
  }

  void setPosition(uint8_t angle) {
    attachOutput();
    resetPosition(angle);
    writeAngle(angle);
    lastActionAt_ = millis(); // Reset timeout tracker
  }

  void resetPosition(uint8_t angle) {
    currentAngle_ = angle;
    startAngle_ = angle;
    targetAngle_ = angle;
    moving_ = false;
  }

  void moveTo(uint8_t targetAngle) {
    if (targetAngle_ == targetAngle && outputAttached_) {
      return;
    }

    attachOutput();
    startAngle_ = currentAngle_;
    targetAngle_ = targetAngle;
    startedAt_ = millis();
    lastActionAt_ = startedAt_; // Reset timeout tracker
    moving_ = startAngle_ != targetAngle_;
    if (!moving_) {
      writeAngle(targetAngle_);
    } else {
      writeAngle(currentAngle_);
    }
  }

  void update(unsigned long now) {
    if (!moving_) {
      // Auto-detach if output is still active and idle time has passed (e.g., 200ms padding)
      if (outputAttached_ && (now - lastActionAt_ >= 200)) {
        detachOutput();
      }
      return;
    }

    const unsigned long elapsed = now - startedAt_;
    if (elapsed >= travelTimeMs_ || travelTimeMs_ == 0) {
      currentAngle_ = targetAngle_;
      moving_ = false;
      writeAngle(currentAngle_);
      lastActionAt_ = now; // Mark the moment movement finished
      return;
    }

    const int16_t angleChange = (int16_t)targetAngle_ - startAngle_;
    const int32_t interpolatedAngle = (int32_t)startAngle_ +
      ((int32_t)angleChange * (int32_t)elapsed / (int32_t)travelTimeMs_);
    currentAngle_ = (uint8_t)interpolatedAngle;
    writeAngle(currentAngle_);
    lastActionAt_ = now; // Keep delaying timeout while moving
  }

  uint8_t currentAngle() const { return currentAngle_; }
  bool isMoving() const { return moving_; }

private:
  void attachOutput() {
    if (!outputAttached_) {
      // Re-configure pin as a peripheral output
      pinMode(pin_, OUTPUT); 
      outputAttached_ = ledcAttach(pin_, SERVO_PWM_FREQUENCY, SERVO_PWM_RESOLUTION);
    }
  }

  // NEW: Detach logic to pull pin LOW and release the LEDC timer
  void detachOutput() {
    if (outputAttached_) {
      ledcDetach(pin_); // Disconnects LEDC from the GPIO pin
      digitalWrite(pin_, LOW); // Forces the floating pin to absolute 0V ground
      outputAttached_ = false;
    }
  }

  void writeAngle(uint8_t angle) {
    ledcWrite(pin_, servoDutyForAngle(angle));
  }

  static uint32_t servoDutyForAngle(uint8_t angle) {
    const uint32_t pwmPeriodUs = 1000000 / SERVO_PWM_FREQUENCY;
    const uint32_t minDuty = (UINT32_C(1) << SERVO_PWM_RESOLUTION) * SERVO_MIN_PULSE_US / pwmPeriodUs;
    const uint32_t maxDuty = (UINT32_C(1) << SERVO_PWM_RESOLUTION) * SERVO_MAX_PULSE_US / pwmPeriodUs;
    return minDuty + ((maxDuty - minDuty) * angle / 180);
  }

  uint8_t pin_;
  uint8_t currentAngle_ = SERVO_CLOSED_ANGLE;
  uint8_t startAngle_ = SERVO_CLOSED_ANGLE;
  uint8_t targetAngle_ = SERVO_CLOSED_ANGLE;
  uint32_t travelTimeMs_ = 1000;
  unsigned long startedAt_ = 0;
  unsigned long lastActionAt_ = 0; // Tracks when idle window began
  bool moving_ = false;
  bool outputAttached_ = false;
};

#endif // SERVO_H