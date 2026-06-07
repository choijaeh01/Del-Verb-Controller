#pragma once

#include <Arduino.h>

static const char DEFAULT_CONFIG_JSON[] PROGMEM = R"json(
{
  "version": 1,
  "deviceName": "DelVerb Ctrl",
  "midiChannel": 2,
  "switchActiveLevel": 0,
  "ble": {
    "deviceName": "FootCtrlPlus",
    "pcMappings": {
      "0": { "action": "scene", "scene": 0 },
      "1": { "action": "scene", "scene": 1 },
      "2": { "action": "scene", "scene": 2 },
      "3": { "action": "scene", "scene": 3 },
      "4": { "action": "scene", "scene": 4 },
      "5": { "action": "scene", "scene": 5 },
      "6": { "action": "scene", "scene": 6 },
      "7": { "action": "scene", "scene": 7 }
    }
  },
  "mappings": {
    "di0_single": { "action": "scene", "scene": 0 },
    "di0_double": { "action": "scene", "scene": 1 },
    "di0_long": { "action": "scene", "scene": 2 },
    "di1_single": { "action": "scene", "scene": 3 },
    "di1_double": { "action": "scene", "scene": 4 },
    "di1_long": { "action": "scene", "scene": 5 },
    "both_press": { "action": "scene", "scene": 6 }
  },
  "scenes": [
    {
      "name": "Warm Rhythm",
      "steps": [
        { "cc": 14, "value": 0, "delayMs": 110 },
        { "cc": 15, "value": 0, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 0, "delayMs": 50 },
        { "cc": 24, "value": 18, "delayMs": 50 },
        { "cc": 22, "value": 14, "delayMs": 50 },
        { "cc": 26, "value": 48, "delayMs": 50 },
        { "cc": 27, "value": 35, "delayMs": 50 },
        { "cc": 28, "value": 18, "delayMs": 50 }
      ]
    },
    {
      "name": "Open Chord Plate",
      "steps": [
        { "cc": 14, "value": 0, "delayMs": 110 },
        { "cc": 15, "value": 1, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 0, "delayMs": 50 },
        { "cc": 24, "value": 26, "delayMs": 50 },
        { "cc": 22, "value": 20, "delayMs": 50 },
        { "cc": 26, "value": 55, "delayMs": 50 },
        { "cc": 27, "value": 70, "delayMs": 50 },
        { "cc": 28, "value": 34, "delayMs": 50 }
      ]
    },
    {
      "name": "Dotted 8th Arp",
      "steps": [
        { "cc": 14, "value": 2, "delayMs": 110 },
        { "cc": 15, "value": 1, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 1, "delayMs": 50 },
        { "cc": 24, "value": 38, "delayMs": 50 },
        { "cc": 22, "value": 32, "delayMs": 50 },
        { "cc": 26, "value": 64, "delayMs": 50 },
        { "cc": 27, "value": 78, "delayMs": 50 },
        { "cc": 28, "value": 28, "delayMs": 50 }
      ]
    },
    {
      "name": "Ambient Fingerpick",
      "steps": [
        { "cc": 14, "value": 1, "delayMs": 110 },
        { "cc": 15, "value": 2, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 4, "delayMs": 50 },
        { "cc": 24, "value": 54, "delayMs": 50 },
        { "cc": 22, "value": 38, "delayMs": 50 },
        { "cc": 26, "value": 42, "delayMs": 50 },
        { "cc": 27, "value": 90, "delayMs": 50 },
        { "cc": 28, "value": 58, "delayMs": 50 }
      ]
    },
    {
      "name": "Heavy Tight",
      "steps": [
        { "cc": 14, "value": 0, "delayMs": 110 },
        { "cc": 15, "value": 0, "delayMs": 110 },
        { "cc": 19, "value": 0, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 0, "delayMs": 50 },
        { "cc": 24, "value": 0, "delayMs": 50 },
        { "cc": 22, "value": 0, "delayMs": 50 },
        { "cc": 26, "value": 50, "delayMs": 50 },
        { "cc": 27, "value": 20, "delayMs": 50 },
        { "cc": 28, "value": 10, "delayMs": 50 }
      ]
    },
    {
      "name": "Heavy Wide",
      "steps": [
        { "cc": 14, "value": 0, "delayMs": 110 },
        { "cc": 15, "value": 1, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 2, "delayMs": 50 },
        { "cc": 24, "value": 16, "delayMs": 50 },
        { "cc": 22, "value": 18, "delayMs": 50 },
        { "cc": 26, "value": 46, "delayMs": 50 },
        { "cc": 27, "value": 65, "delayMs": 50 },
        { "cc": 28, "value": 24, "delayMs": 50 }
      ]
    },
    {
      "name": "Lead Focus",
      "steps": [
        { "cc": 14, "value": 2, "delayMs": 110 },
        { "cc": 15, "value": 1, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 4, "delayMs": 50 },
        { "cc": 24, "value": 42, "delayMs": 50 },
        { "cc": 22, "value": 34, "delayMs": 50 },
        { "cc": 26, "value": 70, "delayMs": 50 },
        { "cc": 27, "value": 72, "delayMs": 50 },
        { "cc": 28, "value": 36, "delayMs": 50 }
      ]
    },
    {
      "name": "Epic Lead",
      "steps": [
        { "cc": 14, "value": 2, "delayMs": 110 },
        { "cc": 15, "value": 2, "delayMs": 110 },
        { "cc": 19, "value": 1, "delayMs": 50 },
        { "cc": 20, "value": 1, "delayMs": 50 },
        { "cc": 25, "value": 5, "delayMs": 50 },
        { "cc": 24, "value": 58, "delayMs": 50 },
        { "cc": 22, "value": 42, "delayMs": 50 },
        { "cc": 26, "value": 74, "delayMs": 50 },
        { "cc": 27, "value": 88, "delayMs": 50 },
        { "cc": 28, "value": 64, "delayMs": 50 }
      ]
    }
  ]
}
)json";
