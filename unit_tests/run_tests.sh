#!/bin/bash
set -e

# Compile and run the unit tests
# We use -Dprivate=public to allow the test harness to inspect private members of the MotorController class
# without modifying the production source code.

g++ -DUNITY_INCLUDE_CONFIG_H -DUNITY_OUTPUT_COLOR -Dprotected=public -Dprivate=public \
    -Iinclude -Iunit_tests/mocks -Iunit_tests/unity -I. \
    -o run_unit_tests \
    unit_tests/test_motor_symmetry.cpp src/MotorController.cpp unit_tests/mocks/Arduino.cpp unit_tests/unity/unity.c

./run_unit_tests
rm run_unit_tests
