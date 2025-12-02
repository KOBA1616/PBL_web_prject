#ifndef ARDUINO_H
#define ARDUINO_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <iostream>
#include <string>

#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define HIGH 1
#define LOW 0

unsigned long millis();
void delay(unsigned long ms);
void pinMode(uint8_t pin, uint8_t mode);
void analogWrite(uint8_t pin, int val);
long map(long x, long in_min, long in_max, long out_min, long out_max);
float constrain(float amt, float low, float high);

class Servo {
public:
    void attach(int pin) { attached_ = true; }
    void writeMicroseconds(int us) { pulse_ = us; }
    bool attached() { return attached_; }
    int readMicroseconds() { return pulse_; }
private:
    bool attached_ = false;
    int pulse_ = 0;
};

// Mock Serial
class MockSerial {
public:
    void println(const char* msg) { std::cout << msg << std::endl; }
    void print(const char* msg) { std::cout << msg; }
    void println(int val) { std::cout << val << std::endl; }
    void printf(const char* format, ...) {}
};

extern MockSerial Serial;

// Mock String
class String {
public:
    std::string s;
    String(const char* str) : s(str) {}
    String() {}
    String& operator+=(const char* str) { s += str; return *this; }
    String& operator+=(const String& other) { s += other.s; return *this; }
    friend String operator+(const String& lhs, const String& rhs) {
        String res;
        res.s = lhs.s + rhs.s;
        return res;
    }
    friend String operator+(const char* lhs, const String& rhs) {
        String res;
        res.s = std::string(lhs) + rhs.s;
        return res;
    }
};


#endif
