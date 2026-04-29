#include <iostream>
#include <unordered_map>
#include "airport_system.h"

int main() {

    AirportSystem airport;

    int n;
    std::cin >> n;

    for (int i = 0; i < n; i++) {
        int type;
        std::cin >> type;

        if (type == 1) {
            std::string id, airline;
            int t, p;
            std::cin >> id >> airline >> t >> p;
            airport.addArrival(id, airline, t, (FlightPriority)p);
        }

        else if (type == 2) {
            std::string id, airline;
            int t, p;
            std::cin >> id >> airline >> t >> p;
            airport.addDeparture(id, airline, t, (FlightPriority)p);
        }

        else if (type == 3) {
            std::string id;
            std::cin >> id;
            airport.addRunway(id);
        }
    }

    airport.runScheduler();

    for (auto &it : airport.getFlights()) {
        auto &f = it.second;

        std::cout << f.id << " "
                  << f.startTime << " "
                  << f.endTime << " "
                  << (f.assignedRunway.empty() ? "-1" : f.assignedRunway)
                  << "\n";
    }

    // Output bumped flights on a dedicated line so api.py can parse them.
    // Format:  BUMPED <count> <id1> <id2> ...
    // This line always appears last in stdout, after all flight lines.
    const auto& bumped = Scheduler::bumpedFlights;
    std::cout << "BUMPED " << bumped.size();
    for (const auto& bid : bumped)
        std::cout << " " << bid;
    std::cout << "\n";

    return 0;
}