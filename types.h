#pragma once

using TimePoint = int;

enum FlightPriority {
EMERGENCY = 0,
PRIORITY  = 1,
NORMAL    = 2,
CARGO     = 3
};

enum FlightType {
ARRIVAL,
DEPARTURE
};

constexpr int SLOT_DURATION = 5;
