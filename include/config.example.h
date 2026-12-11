/*
 *
 * @file config.h
 *
 */

 /*
 *  © 2026 Ross Scanlon
 *
 */

#ifndef CONFIG_H
#define CONFIG_H


/*
 * these can be used to alter the servo control mechanisme
 * the values here are the default values
 * uncomment them to change the settings
 */

//#define SERVO_PWM_FREQUENCY 50
//#define SERVO_PWM_RESOLUTION 16
//#define SERVO_MIN_PULSE_US 1000
//#define SERVO_MAX_PULSE_US 2000


// To enable DCC address learning mode uncomment this
#define LEARNING

// To display debug messages uncomment this.
#define DEBUG_MSG

// To display idle DCC messages comment out this
#define IGNORE_IDLE_MSG

#endif
