#pragma once
#include "scheduler.h"
#include <unordered_map>

class AirportSystem {
private:
std::unordered_map<std::string, Flight> flights;
std::unordered_map<std::string, Runway> runways;

public:

bool addArrival(const std::string& id,
                const std::string& airline,
                TimePoint t,
                FlightPriority p) {
    if (flights.count(id)) return false;
    flights[id] = Flight(id, airline, t, p, ARRIVAL);
    return true;
}

bool addDeparture(const std::string& id,
                  const std::string& airline,
                  TimePoint t,
                  FlightPriority p) {
    if (flights.count(id)) return false;
    flights[id] = Flight(id, airline, t, p, DEPARTURE);
    return true;
}

bool addRunway(const std::string& id) {
    if (runways.count(id)) return false;
    runways[id] = Runway(id);
    return true;
}

void runScheduler() {
    Scheduler::schedule(flights, runways);
}

std::unordered_map<std::string, Flight>& getFlights() {
    return flights;
}

std::unordered_map<std::string, Runway>& getRunways() {
    return runways;
}

};
