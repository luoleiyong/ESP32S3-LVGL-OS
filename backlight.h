#pragma once
#include <Arduino.h>

void blBegin();
void blSetPercent(uint8_t percent);
uint8_t blGetPercent();
void blFadeTo(uint8_t percent, uint16_t ms);
