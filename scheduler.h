#pragma once
#include "models.h"
#include <unordered_map>
#include <queue>
#include <climits>

class Scheduler {
public:

    struct Compare {
        bool operator()(const Flight& a, const Flight& b) const {
            if (a.priority != b.priority)
                return a.priority > b.priority;
            return a.originalTime > b.originalTime;
        }
    };

    // FIX 3: priority cost is now INVERTED so lower enum value = higher urgency = lower cost.
    // EMERGENCY(0) → cost 0, PRIORITY(1) → cost 5, NORMAL(2) → cost 10, CARGO(3) → cost 15.
    // Previously it was (priority * 5), which gave EMERGENCY the smallest bonus — backwards.
    static int priorityWeight(FlightPriority p) {
        const int MAX_PRIORITY = static_cast<int>(CARGO);
        return (MAX_PRIORITY - static_cast<int>(p)) * 5;
    }

    static int typeWeight(FlightType t) {
        return (t == ARRIVAL) ? 0 : 3;
    }

    static bool tryPreempt(Flight& incoming,
                           std::unordered_map<std::string, Flight>& flights,
                           std::unordered_map<std::string, Runway>& runways) {

        if (incoming.priority != EMERGENCY) return false;

        for (auto& it : runways) {
            std::string rid = it.first;
            Runway& r = it.second;

            // FIX 4: collect candidate slots into a separate vector BEFORE modifying
            // r.schedule, so we never iterate a container we are mutating.
            // Previously: `for (auto& slot : r.schedule)` + `r.removeSlot()` inside =
            // undefined behaviour (vector invalidated during range-for).
            std::vector<std::pair<TimePoint, TimePoint>> slots_snapshot(r.schedule);

            for (auto& slot : slots_snapshot) {

                for (auto& it2 : flights) {
                    std::string fid = it2.first;
                    Flight& f = it2.second;

                    if (!f.active) continue;

                    if (f.assignedRunway == rid &&
                        f.startTime == slot.first &&
                        f.endTime == slot.second &&
                        f.priority > incoming.priority) {

                        r.removeSlot(slot.first, slot.second);

                        f.assignedRunway = "";
                        f.startTime = f.originalTime;
                        f.endTime = f.originalTime + SLOT_DURATION;
                        f.status = "rescheduled";

                        return true;
                    }
                }
            }
        }
        return false;
    }

    // Holds the IDs of flights that were bumped +5 min due to arrival-time conflicts.
    // Cleared and repopulated on every call to schedule().
    // Defined (not just declared) below the class body — C++11/14 safe.
    static std::vector<std::string> bumpedFlights;

    // resolveArrivalConflicts — called once at the start of schedule().
    // Groups active flights by originalTime. Where two or more share the same
    // arrival time, the lower-priority one (higher enum value) has its
    // originalTime pushed forward by CONFLICT_DELAY minutes.
    // Ties in priority are broken by flight id (lexicographic) so the result
    // is deterministic. The "winning" flight keeps its slot; every other
    // flight in the group is bumped by CONFLICT_DELAY and recorded in
    // bumpedFlights so the API can report it to the frontend.
    static void resolveArrivalConflicts(std::unordered_map<std::string, Flight>& flights) {
        const int CONFLICT_DELAY = 5;

        // group flight ids by arrival time
        std::unordered_map<TimePoint, std::vector<std::string>> byTime;
        for (auto& it : flights) {
            if (it.second.active)
                byTime[it.second.originalTime].push_back(it.first);
        }

        bumpedFlights.clear();

        for (auto& bucket : byTime) {
            auto& ids = bucket.second;
            if (ids.size() < 2) continue;

            // sort: lowest priority enum (highest urgency) first,
            // then by id for a stable tie-break
            std::sort(ids.begin(), ids.end(), [&](const std::string& a, const std::string& b) {
                const Flight& fa = flights.at(a);
                const Flight& fb = flights.at(b);
                if (fa.priority != fb.priority)
                    return fa.priority < fb.priority; // EMERGENCY(0) beats NORMAL(2)
                return a < b;                         // stable tie-break by id
            });

            // keep ids[0] as-is; bump everyone else by CONFLICT_DELAY each
            for (size_t i = 1; i < ids.size(); ++i) {
                Flight& f = flights.at(ids[i]);
                f.originalTime += CONFLICT_DELAY * static_cast<int>(i);
                f.startTime     = f.originalTime;
                f.endTime       = f.originalTime + SLOT_DURATION;
                bumpedFlights.push_back(f.id);
            }
        }
    }

    static void schedule(std::unordered_map<std::string, Flight>& flights,
                         std::unordered_map<std::string, Runway>& runways) {

        for (auto& it : runways)
            it.second.schedule.clear();

        for (auto& it : flights) {
            Flight& f = it.second;
            f.startTime = f.originalTime;
            f.endTime   = f.originalTime + SLOT_DURATION;
            f.assignedRunway = "";
            f.status = "pending";
        }

        // Resolve same-arrival-time conflicts BEFORE building the priority queue.
        // This adjusts originalTime on the lower-priority flights so the rest of
        // the scheduler sees no duplicate arrival slots.
        resolveArrivalConflicts(flights);

        std::priority_queue<Flight, std::vector<Flight>, Compare> pq;

        for (auto& it : flights) {
            if (it.second.active)
                pq.push(it.second);
        }

        while (!pq.empty()) {

            Flight cur = pq.top();
            pq.pop();

            Flight& f = flights[cur.id];

            tryPreempt(f, flights, runways);

            Runway* best = nullptr;
            int bestTime = INT_MAX;
            int bestCost = INT_MAX;

            for (auto& it : runways) {

                Runway& r = it.second;

                int t = r.getNextAvailableTime(f.originalTime);
                int delay = t - f.originalTime;

                // FIX 3 (used here): priorityWeight now correctly favours
                // low-priority-enum (high urgency) flights with lower cost.
                int cost = delay
                         + priorityWeight(f.priority)
                         + typeWeight(f.type)
                         + (int)r.schedule.size();

                if (cost < bestCost) {
                    bestCost = cost;
                    bestTime = t;
                    best = &r;
                }
            }

            if (best) {
                f.startTime = bestTime;
                f.endTime   = bestTime + SLOT_DURATION;
                f.assignedRunway = best->id;
                f.status = "allocated";
                best->assign(f.startTime, f.endTime);
            } 
            else {
                f.status = "waiting";
            }
        }
    }
};

// Out-of-class definition required for static data members in C++11/14.
// (C++17 would allow `static inline` inside the class — but this is safer.)
std::vector<std::string> Scheduler::bumpedFlights;