#include <Arduino.h>
#include <unity.h>
#include "MotorController.h"

// Mock Arduino functions
unsigned long _millis_val = 0;
unsigned long millis() { return _millis_val; }
void delay(unsigned long ms) { _millis_val += ms; }

// Mock pins
int left_pin = 1;
int left_rev_pin = 2;
int right_pin = 3;
int right_rev_pin = 4;

MotorController* controller;

void setUp(void) {
    controller = new MotorController(left_pin, left_rev_pin, right_pin, right_rev_pin);
    controller->attach();
    // Simulate calibration
    controller->calibrateESCs();
    // Fast forward calibration
    for(int i=0; i<7000; i+=100) {
        delay(100);
        controller->update();
    }
    // controller->isCalibrated() should be true now
    // And it is in "first start pending" mode

    // Simulate START
    controller->resume();

    // Now state should be RUNNING
}

void tearDown(void) {
    delete controller;
}

// We need to inspect private members or use a subclass to verify pulses.
// Since we can't easily access private members in C++ without friend classes or hacking,
// we will inherit and expose them.

class TestableMotorController : public MotorController {
public:
    TestableMotorController(int l, int lr, int r, int rr) : MotorController(l, lr, r, rr) {}

    uint16_t getTargetLeftPulse() { return targetLeftPulse_; }
    uint16_t getTargetRightPulse() { return targetRightPulse_; }
    uint16_t getTargetLeftRev() { return targetLeftReversePulse_; }
    uint16_t getTargetRightRev() { return targetRightReversePulse_; }
};

TestableMotorController* t_controller;

void setUpTestable(void) {
    t_controller = new TestableMotorController(left_pin, left_rev_pin, right_pin, right_rev_pin);
    t_controller->attach();
    // Simulate calibration sequence manually or just assume we can drive
    // To drive, we need to be calibrated.

    // Cheat: We can't set private `calibrated_` to true easily.
    // We must run the calibration sequence.
    t_controller->calibrateESCs();
    // Max pulse phase (2000ms)
    delay(2100);
    t_controller->update(); // Transitions to MIN
    // Min pulse phase (3000ms)
    delay(3100);
    t_controller->update(); // Transitions to NEUTRAL
    // Neutral pulse phase (1000ms)
    delay(1100);
    t_controller->update(); // Transitions to COMPLETE

    // Now calibrated.
    t_controller->resume(); // Start running
}

void tearDownTestable(void) {
    delete t_controller;
}

void test_symmetric_forward() {
    // Forward (0, -1) -> Full Forward
    // norm_y = -1. forward_power = 1.
    t_controller->drive(0, -82.5, 82.5);

    // left = 1, right = 1
    // Pulse: 1940

    uint16_t left = t_controller->getTargetLeftPulse();
    uint16_t right = t_controller->getTargetRightPulse();

    TEST_ASSERT_EQUAL(left, right);
    TEST_ASSERT_EQUAL(1940, left);
}

void test_symmetric_backward() {
    // Backward (0, 1) -> Full Backward
    // norm_y = 1. forward_power = -1.
    t_controller->drive(0, 82.5, 82.5);

    // left = -1, right = -1
    // Pulse: 1940 (since reverse is handled by separate pin)
    // Reverse pin should be ON

    uint16_t left = t_controller->getTargetLeftPulse();
    uint16_t right = t_controller->getTargetRightPulse();
    uint16_t leftRev = t_controller->getTargetLeftRev();
    uint16_t rightRev = t_controller->getTargetRightRev();

    TEST_ASSERT_EQUAL(left, right);
    TEST_ASSERT_EQUAL(1940, left); // Magnitude is full
    TEST_ASSERT_EQUAL(1940, leftRev); // Reverse signal ON
    TEST_ASSERT_EQUAL(1940, rightRev);
}

void test_turn_symmetry() {
    // Turn Right (1, 0)
    // norm_x = 1. turn_power = 1.
    // left = -1, right = 1
    t_controller->drive(82.5, 0, 82.5);

    uint16_t r_left = t_controller->getTargetLeftPulse();
    uint16_t r_right = t_controller->getTargetRightPulse();
    uint16_t r_leftRev = t_controller->getTargetLeftRev();
    uint16_t r_rightRev = t_controller->getTargetRightRev();

    // Turn Left (-1, 0)
    // norm_x = -1. turn_power = -1.
    // left = 1, right = -1
    t_controller->drive(-82.5, 0, 82.5);

    uint16_t l_left = t_controller->getTargetLeftPulse();
    uint16_t l_right = t_controller->getTargetRightPulse();
    uint16_t l_leftRev = t_controller->getTargetLeftRev();
    uint16_t l_rightRev = t_controller->getTargetRightRev();

    // Compare Right Turn vs Left Turn
    // Right Turn: Left motor reverses, Right motor forwards
    // Left Turn: Left motor forwards, Right motor reverses

    // Left motor in Right Turn (reverse full) should match Right motor in Left Turn (reverse full)
    TEST_ASSERT_EQUAL(r_left, l_right);
    TEST_ASSERT_EQUAL(r_leftRev, l_rightRev); // Both should be ON (reverse)

    // Right motor in Right Turn (forward full) should match Left motor in Left Turn (forward full)
    TEST_ASSERT_EQUAL(r_right, l_left);
    TEST_ASSERT_EQUAL(r_rightRev, l_leftRev); // Both should be OFF (forward)
}

void test_diagonal_symmetry() {
    // Forward Right (0.707, -0.707)
    // norm_x = 0.707, norm_y = -0.707
    // forward = 0.707, turn = 0.707
    // left = 0, right = 1.414 -> 1.0

    t_controller->drive(58.3, -58.3, 82.5); // approx 0.707 * 82.5

    uint16_t fr_left = t_controller->getTargetLeftPulse();
    uint16_t fr_right = t_controller->getTargetRightPulse();

    // Forward Left (-0.707, -0.707)
    // norm_x = -0.707, norm_y = -0.707
    // forward = 0.707, turn = -0.707
    // left = 1.414 -> 1.0, right = 0

    t_controller->drive(-58.3, -58.3, 82.5);

    uint16_t fl_left = t_controller->getTargetLeftPulse();
    uint16_t fl_right = t_controller->getTargetRightPulse();

    // FR Left (0) should match FL Right (0)
    // FR Right (1) should match FL Left (1)

    // Allowing small margin for float calc differences if necessary, but exact match expected for logic
    TEST_ASSERT_EQUAL(fr_left, fl_right);
    TEST_ASSERT_EQUAL(fr_right, fl_left);
}

int main(int argc, char **argv) {
    setUpTestable();
    UNITY_BEGIN();
    RUN_TEST(test_symmetric_forward);
    RUN_TEST(test_symmetric_backward);
    RUN_TEST(test_turn_symmetry);
    RUN_TEST(test_diagonal_symmetry);
    UNITY_END();
    tearDownTestable();
    return 0;
}
