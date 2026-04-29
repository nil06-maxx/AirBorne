from flask import Flask, request, jsonify, send_from_directory
import subprocess
import os
import sys

app = Flask(__name__, static_folder='../frontend', static_url_path='')

flights = {}
runways = {}
history = []

BASE_DIR = os.path.dirname(os.path.abspath(__file__))

# FIX 1: cross-platform engine path — works on Windows, Linux, Mac
ENGINE_NAME = "engine.exe" if sys.platform == "win32" else "engine"
ENGINE_PATH = os.path.join(BASE_DIR, "..", "backend", ENGINE_NAME)


# ---------------- ENGINE ----------------
def run_engine():
    cmds = []

    for f in flights.values():
        name = f['name'].replace(" ", "_")
        cmds.append(f"1 {f['id']} {name} {f['time']} {f['priority']}")

    for r in runways.values():
        if not r.get("maintenance"):
            cmds.append(f"3 {r['id']}")

    input_data = str(len(cmds)) + "\n" + "\n".join(cmds)

    result = subprocess.run(
        ENGINE_PATH,
        input=input_data,
        text=True,
        capture_output=True
    )

    if result.returncode != 0:
        print("ENGINE ERROR:", result.stderr)
        return

    output = result.stdout.strip().split("\n")

    # reset all flights before assigning new results
    for f in flights.values():
        f["runway"] = None
        f["status"] = "pending"
        f.pop("bumped", None)          # clear any previous bump flag

    # FIX 2: track which flights are newly allocated this run
    # so we only append to history once per allocation, not on every poll
    newly_allocated = set()

    for line in output:
        parts = line.split()
        if not parts:
            continue

        # Parse the BUMPED sentinel line emitted last by main.cpp
        # Format: BUMPED <count> [id1 id2 ...]
        if parts[0] == "BUMPED":
            bumped_ids = parts[2:]   # skip "BUMPED" and count
            for bid in bumped_ids:
                if bid in flights:
                    flights[bid]["bumped"] = True   # flag shown in frontend
            continue

        if len(parts) < 4:
            continue

        fid, start, end, rid = parts

        if fid in flights:
            if rid == "-1":
                flights[fid]["runway"] = None
                flights[fid]["status"] = "delayed"
            else:
                flights[fid]["runway"] = str(rid)
                flights[fid]["status"] = "allocated"
                newly_allocated.add(fid)

    # FIX 2 (cont): only add to history if this flight wasn't already recorded
    existing_history_ids = {h["flight_id"] for h in history}
    for fid in newly_allocated:
        if fid not in existing_history_ids:
            f = flights[fid]
            history.append({
                "flight_id": fid,
                "flight": f["name"],
                "type": "emergency" if f["priority"] == 0 else "normal",
                "runway": f["runway"],
                "time": f["time"],
                "departure_time": f.get("departure_time", -1),
                "status": "allocated"
            })


# ---------------- ROUTES ----------------

@app.route('/')
def index():
    return send_from_directory('../frontend', 'index.html')


@app.route('/status')
def status():
    run_engine()

    out_flights = []
    for f in flights.values():
        out_flights.append({
            "id": int(f["id"]),
            "name": f["name"],
            "type": "emergency" if f["priority"] == 0 else "normal",
            "time": f["time"],
            "departure_time": f.get("departure_time", -1),
            "runway": f.get("runway"),
            "status": f.get("status", "pending"),
            "bumped": f.get("bumped", False),
            "active": True
        })

    out_runways = []
    for r in runways.values():
        assigned = [f for f in flights.values() if f.get("runway") == r["id"]]

        out_runways.append({
            "id": int(r["id"]),
            "name": r["name"],
            "available": len(assigned) == 0,
            "maintenance": r.get("maintenance", False),
            "current_flight": assigned[0]["id"] if assigned else None,
            "queue": []
        })

    return jsonify({
        "flights": out_flights,
        "runways": out_runways,
        "history": history
    })


# ---------------- FLIGHTS ----------------

@app.route('/add_flight', methods=['POST'])
def add_flight():
    d = request.json
    fid = str(d["id"])

    flights[fid] = {
        "id": fid,
        "name": d["name"],
        "time": int(d["time"]),
        "priority": 0 if d["type"] == "emergency" else 2,
        "departure_time": d.get("departure_time", -1),
        "status": "pending"
    }

    return jsonify({"message": "flight added"})


@app.route('/delete_flight', methods=['POST'])
def delete_flight():
    fid = str(request.json.get("id"))
    flights.pop(fid, None)
    # FIX 2: also clean up history when a flight is deleted
    global history
    history = [h for h in history if h["flight_id"] != fid]
    return jsonify({"message": "flight removed"})


# ---------------- RUNWAYS ----------------

@app.route('/add_runway', methods=['POST'])
def add_runway():
    d = request.json
    rid = str(d["id"])

    runways[rid] = {
        "id": rid,
        "name": d["name"],
        "maintenance": False
    }

    return jsonify({"message": "runway added"})


@app.route('/delete_runway', methods=['POST'])
def delete_runway():
    rid = str(request.json.get("id"))
    runways.pop(rid, None)
    return jsonify({"message": "runway removed"})


@app.route('/maintenance_runway', methods=['POST'])
def maintenance_runway():
    rid = str(request.json.get("id"))
    if rid in runways:
        runways[rid]["maintenance"] = not runways[rid].get("maintenance", False)
        return jsonify({"message": "maintenance toggled"})
    return jsonify({"error": "runway not found"})


@app.route('/clear_runway', methods=['POST'])
def clear_runway():
    rid = str(request.json.get("runway_id"))

    for f in flights.values():
        if f.get("runway") == rid:
            f["runway"] = None
            f["status"] = "pending"
            # FIX 2: remove from history so it can be re-recorded on next allocation
            global history
            history = [h for h in history if h["flight_id"] != f["id"]]

    return jsonify({"message": "runway cleared"})


# ---------------- ALLOCATION ----------------

@app.route('/auto_allocate_all', methods=['POST'])
def auto_allocate_all():
    run_engine()
    return jsonify({"message": "auto allocation done"})


@app.route('/allocate_runway', methods=['POST'])
def allocate_runway():
    run_engine()
    return jsonify({"message": "allocation handled by engine"})


# ---------------- DELAY ----------------

@app.route('/set_delay_time', methods=['POST'])
def set_delay_time():
    fid = str(request.json.get("flight_id"))
    t = int(request.json.get("new_time"))

    if fid in flights:
        flights[fid]["time"] = t
        flights[fid]["status"] = "pending"
        # FIX 2: remove from history so the re-allocation is recorded fresh
        global history
        history = [h for h in history if h["flight_id"] != fid]
        return jsonify({"message": "delay updated"})

    return jsonify({"error": "flight not found"})


# ---------------- RUN ----------------

if __name__ == '__main__':
    app.run(debug=True)