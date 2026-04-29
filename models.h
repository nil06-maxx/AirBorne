#pragma once
#include "types.h"
#include <string>
#include <vector>
#include <algorithm>

struct Flight {
std::string id;
std::string airline;


TimePoint originalTime;
TimePoint startTime;
TimePoint endTime;

FlightPriority priority;
FlightType type;

std::string assignedRunway;

std::string status;
bool active;

Flight() = default;

Flight(std::string id_, std::string airline_, TimePoint t,
       FlightPriority p, FlightType ty)
    : id(id_), airline(airline_), originalTime(t),
      startTime(t), endTime(t + SLOT_DURATION),
      priority(p), type(ty),
      assignedRunway(""), status("pending"), active(true) {}


};

struct Runway {
std::string id;
std::vector<std::pair<TimePoint, TimePoint>> schedule;

Runway() = default;
Runway(std::string id_) : id(id_) {}

TimePoint getNextAvailableTime(TimePoint t) {
    while (true) {
        bool conflict = false;
        for (auto &s : schedule) {
            if (std::max(t, s.first) < std::min(t + SLOT_DURATION, s.second)) {
                t = s.second;
                conflict = true;
                break;
            }
        }
        if (!conflict) break;
    }
    return t;
}

void assign(TimePoint s, TimePoint e) {
    schedule.push_back({s, e});
    std::sort(schedule.begin(), schedule.end());
}

void removeSlot(TimePoint s, TimePoint e) {
    schedule.erase(std::remove(schedule.begin(), schedule.end(),
                  std::make_pair(s, e)), schedule.end());
}

};
