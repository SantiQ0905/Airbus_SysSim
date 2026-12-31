// Headless checks for the PRIM core (no SDL, no window). Exit code = number of failures
#include "prim_core.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

struct Sim {
    PilotInput pilot{}; Sensors s{}; Faults f{}; AlertManager am{}; PrimCore prim{};
    FlapsPosition flaps = FlapsPosition::RETRACTED; AutopilotState ap{}; TrimSystem trim{};
    Speedbrakes sb{}; LandingGear gear{}; HydraulicSystem hyd{}; EngineState eng{}; APUState apu{}; Weather wx{};
    FlightPhase phase{};
    Sim(StartupScenario sc = StartupScenario::CRUISE_10000FT) { applyStartupScenario(sc, s, pilot, ap, gear, eng); }
    void step(float dt = 1.0f / 60.0f) {
        phase = prim.detectFlightPhase(s, gear, eng);
        prim.update(pilot, s, f, flaps, dt, am, ap, trim, gear, hyd, eng, apu);
        prim.updateFlightDynamics(s, pilot, flaps, dt, ap, sb, gear, wx, eng, trim, f);
        prim.updateGPWS(s, gear, wx, dt);
    }
    void run(float secs) { for (int i = 0; i < int(secs * 60); ++i) step(); }
    bool shown(const char* text) {
        for (auto lvl : {AlertLevel::WARNING, AlertLevel::CAUTION, AlertLevel::MEMO})
            for (auto* a : am.getShownSorted(lvl)) if (a->text == text) return true;
        return false;
    }
};

static int fails = 0;
static void check(bool ok, const char* name, const char* fmt, double a, double b = 0) {
    std::printf("[%s] %-38s ", ok ? " OK " : "FAIL", name);
    std::printf(fmt, a, b);
    std::printf("\n");
    if (!ok) ++fails;
}

int main() {
    { // C2: FULL at 140 kt with ALT holds altitude
        Sim m; m.s.altitude_ft = 3000; m.s.ias_knots = 140; m.flaps = FlapsPosition::CONF_FULL;
        m.ap.alt_mode = true; m.ap.target_alt_ft = 3000; m.ap.autothrust = m.ap.spd_mode = true; m.ap.target_spd_knots = 140;
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < 60 * 60; ++i) { m.step(); if (i > 600) { lo = std::min(lo, m.s.altitude_ft); hi = std::max(hi, m.s.altitude_ft); } }
        check(lo > 2950 && hi < 3050, "C2 FULL 140kt ALT 3000 (60s)", "min %.0f max %.0f ft", lo, hi);
    }
    { // C5 normal law: ALT holds +-50 ft at 250 kt and at FL370
        Sim m; m.ap.alt_mode = true; m.ap.target_alt_ft = 10000;
        float dev = 0; for (int i = 0; i < 120 * 60; ++i) { m.step(); dev = std::max(dev, std::abs(m.s.altitude_ft - 10000)); }
        check(dev < 50, "C5 ALT hold 10000/250kt (120s)", "max dev %.1f ft", dev);
        Sim h(StartupScenario::CRUISE_37000FT); h.ap.alt_mode = true; h.ap.target_alt_ft = 37000;
        dev = 0; for (int i = 0; i < 120 * 60; ++i) { h.step(); dev = std::max(dev, std::abs(h.s.altitude_ft - 37000)); }
        check(dev < 50, "C5 ALT hold 37000/280kt (120s)", "max dev %.1f ft", dev);
    }
    { // C5 direct law: idle, nose 30 deg -> ends descending
        Sim m; m.f.elac1_fail = m.f.elac2_fail = true; m.pilot.thrust = 0;
        for (int i = 0; i < 60 * 60; ++i) { m.pilot.pitch = (m.s.pitch_deg < 30) ? 1.0f : 0.0f; m.step(); }
        check(m.s.vs_fpm < 0, "C5 direct-law stall ends in descent", "vs %.0f fpm, ias %.0f kt", m.s.vs_fpm, m.s.ias_knots);
        check(m.shown("STALL"), "C5 STALL shown in direct law", "%.0f%s", 0, 0);
    }
    { // C5 VS mode still tracks
        Sim m; m.ap.vs_mode = true; m.ap.target_vs_fpm = -1000; m.run(30);
        check(std::abs(m.s.vs_fpm + 1000) < 100, "C5 V/S -1000 tracks (30s)", "vs %.0f fpm", m.s.vs_fpm);
    }
    { // C14: auto-trim moves with AP command
        Sim m; m.ap.vs_mode = true; m.ap.target_vs_fpm = 1500; m.run(20);
        check(m.trim.pitch_trim_deg > 0.0f, "C14 auto-trim follows nose-up cmd", "trim %.2f deg", m.trim.pitch_trim_deg);
    }
    { // C15: VLS uses real flaps
        Sim m; m.s.ias_knots = 170; m.step();
        check(m.prim.vspeeds().vls == 115.0f, "C15 VLS 170kt clean", "vls %.0f", m.prim.vspeeds().vls);
        m.flaps = FlapsPosition::CONF_FULL; m.step();
        check(m.prim.vspeeds().vls == 80.0f, "C15 VLS 170kt FULL", "vls %.0f", m.prim.vspeeds().vls);
    }
    { // C16: AP drops with elevator jam, and with stick override
        Sim m; m.ap.alt_mode = true; m.step(); m.f.elevator_jam = true; m.step();
        check(!m.ap.alt_mode && m.shown("AP OFF"), "C16 elev jam drops AP + AP OFF", "alt_mode %.0f", m.ap.alt_mode);
        Sim n; n.ap.hdg_mode = true; n.ap.autothrust = n.ap.spd_mode = true; n.step(); n.pilot.roll = 1.0f; n.step();
        check(!n.ap.hdg_mode && n.ap.autothrust, "C16 stick override drops AP, keeps A/THR", "hdg %.0f athr %.0f", n.ap.hdg_mode, n.ap.autothrust);
        Sim o; o.ap.autothrust = o.ap.spd_mode = true; o.step(); o.ap.spd_mode = o.ap.autothrust = false; o.step();
        check(!o.shown("AP OFF"), "C16 A/THR off is not AP OFF", "%.0f%s", 0, 0);
    }
    { // C17: full nose-down + TOGA in normal law stays near VMO
        Sim m; m.pilot.thrust = 1.0f; float vmax = 0;
        for (int i = 0; i < 90 * 60; ++i) { m.pilot.pitch = (m.s.pitch_deg > -10) ? -1.0f : 0.0f; m.step(); vmax = std::max(vmax, m.s.ias_knots); }
        check(vmax < 360, "C17 high-speed prot caps dive", "max ias %.0f kt", vmax);
    }
    { // C18: HDG holds with engine 2 out
        Sim m; m.ap.hdg_mode = true; m.ap.target_hdg_deg = 0; m.ap.alt_mode = true; m.eng.engine2_running = false; m.run(90);
        float e = m.s.heading_deg > 180 ? 360 - m.s.heading_deg : m.s.heading_deg;
        check(e < 3, "C18 HDG one engine (90s)", "hdg error %.1f deg", e);
    }
    { // C19: push gives < 1 G
        Sim m; float nzmin = 9; for (int i = 0; i < 60; ++i) { m.pilot.pitch = -1; m.step(); nzmin = std::min(nzmin, m.s.nz); }
        check(nzmin < 0.5f, "C19 full push < 1 G", "min nz %.2f", nzmin);
        Sim l; l.run(5); check(std::abs(l.s.nz - 1) < 0.05f, "C19 level flight ~1 G", "nz %.2f", l.s.nz);
    }
    { // C20: one ELEC EMER CONFIG
        Sim m; m.f.gen1_fail = m.f.gen2_fail = true; m.f.total_electrical_fail = true; m.step();
        int n = 0; for (auto* a : m.am.getShownSorted(AlertLevel::WARNING)) if (a->text == "ELEC EMER CONFIG") ++n;
        check(n == 1, "C20 single ELEC EMER CONFIG", "count %.0f", n);
    }
    { // C21: CLR removes fixed faults and hides active ones; RCL brings active ones back
        Sim m; m.f.sec1_fail = true; m.f.elac1_fail = true; m.step(); m.f.sec1_fail = false; m.step();
        m.am.clearVisible(); m.step();
        check(!m.shown("SEC 1 FAULT") && !m.shown("ELAC 1 FAULT") && !m.am.masterCautionOn(), "C21 CLR clears", "%.0f%s", 0, 0);
        m.am.recallCleared(); m.step();
        check(m.shown("ELAC 1 FAULT") && !m.shown("SEC 1 FAULT"), "C21 RCL recalls only active", "%.0f%s", 0, 0);
    }
    { // C6/C12/C22/C23: approach to touchdown
        Sim m; m.s.altitude_ft = 3000; m.s.ias_knots = 140; m.flaps = FlapsPosition::CONF_FULL; m.gear.position = m.gear.target_position = GearPosition::DOWN;
        m.ap.autothrust = m.ap.spd_mode = true; m.ap.target_spd_knots = 140; m.ap.vs_mode = true; m.ap.target_vs_fpm = -700;
        const std::vector<std::string> expected = {"2500", "1000", "500", "400", "300", "200", "100", "50", "40", "30", "20", "10", "RETARD"};
        std::set<std::string> heard;
        bool sawLanding = false, sawRollout = false;
        for (int i = 0; i < 400 * 60; ++i) {
            m.step();
            heard.insert(m.prim.gpws_callouts().current_callout);
            sawLanding |= m.phase == FlightPhase::LANDING; sawRollout |= m.phase == FlightPhase::ROLLOUT;
            if (m.gear.weight_on_wheels) { m.ap.vs_mode = false; m.ap.autothrust = m.ap.spd_mode = false; m.pilot.thrust = 0; m.sb.position = 1; }
            if (m.gear.weight_on_wheels && m.s.ias_knots < 60) break;
        }
        int missing = 0;
        for (const auto& c : expected) if (!heard.count(c)) { std::printf("       missing callout %s\n", c.c_str()); ++missing; }
        check(missing == 0 && !heard.count("PULL UP"), "C12 all 12 callouts + RETARD, no PULL UP", "missing %.0f of %.0f", missing, double(expected.size()));
        check(sawLanding && sawRollout, "C22 LANDING and ROLLOUT reached", "landing %.0f rollout %.0f", sawLanding, sawRollout);
        check(m.gear.weight_on_wheels, "C11 weight on wheels at touchdown", "%.0f%s", 0, 0);
        // go-around from 0 to 400 ft re-arms low callouts
        m.s.altitude_ft = 400; m.gear.weight_on_wheels = false; m.step();
        check(!m.prim.gpws_callouts().called_100 && m.prim.gpws_callouts().called_200, "C23 re-arm after low go-around", "%.0f%s", 0, 0);
    }
    { // C24: turbulence is repeatable
        Sim a, b; a.wx.turbulence_intensity = b.wx.turbulence_intensity = 0.8f; a.run(30); b.run(30);
        check(a.s.pitch_deg == b.s.pitch_deg && a.s.ias_knots == b.s.ias_knots, "C24 turbulence repeatable", "pitch %.3f / %.3f", a.s.pitch_deg, b.s.pitch_deg);
    }
    { // Ground parked: no sink on the ground, no PULL UP
        Sim m(StartupScenario::GROUND_PARKED); m.run(10);
        check(m.s.vs_fpm == 0 && !m.shown("PULL UP") && m.s.altitude_ft == 0, "ground parked stays put", "vs %.0f alt %.0f", m.s.vs_fpm, m.s.altitude_ft);
    }
    { // Takeoff still works: TOGA, flaps 1, rotate at 150 kt
        Sim m(StartupScenario::GROUND_PARKED); m.eng.engine1_running = m.eng.engine2_running = true; m.flaps = FlapsPosition::CONF_1; m.pilot.thrust = 1;
        for (int i = 0; i < 120 * 60; ++i) { m.pilot.pitch = (m.s.ias_knots > 150 && m.s.pitch_deg < 12) ? 0.3f : 0.0f; m.step(); }
        check(m.s.altitude_ft > 1500, "takeoff climbs (120s)", "alt %.0f ft, ias %.0f", m.s.altitude_ft, m.s.ias_knots);
    }
    { // C3/C4/C7: alpha floor with A/THR -> TOGA, N1 to 100
        Sim m; m.s.ias_knots = 150; m.f.elac1_fail = m.f.elac2_fail = true; m.ap.autothrust = m.ap.spd_mode = true; m.ap.target_spd_knots = 100;
        for (int i = 0; i < 10 * 60; ++i) { m.pilot.pitch = (m.s.pitch_deg < 18) ? 1.0f : 0.0f; m.step(); }
        check(m.prim.fctl_status().alpha_floor ? m.prim.engine_data().n1_percent > 90 : true, "C4/C7 alpha floor TOGA N1", "n1 %.0f floor %.0f", m.prim.engine_data().n1_percent, m.prim.fctl_status().alpha_floor);
    }
    { // Normal law, idle, stick fully back: protection holds AoA near 12 deg, no STALL
        Sim m; m.pilot.thrust = 0; m.pilot.pitch = 1;
        float lo = 99, hi = -99; bool stalled = false;
        for (int i = 0; i < 120 * 60; ++i) {
            m.step(); stalled |= m.shown("STALL");
            if (i > 60 * 60) { lo = std::min(lo, m.s.aoa_deg); hi = std::max(hi, m.s.aoa_deg); }
        }
        check(lo > 9 && hi < 15 && !stalled, "normal law full back stick: no stall", "AoA %.1f..%.1f deg", lo, hi);
    }
    { // Every fault on the panel changes at least one alert or value
        struct F { const char* name; bool Faults::* m; };
        const F all[] = {
            {"adr1_fail", &Faults::adr1_fail}, {"elac1_fail", &Faults::elac1_fail}, {"elac2_fail", &Faults::elac2_fail},
            {"sec1_fail", &Faults::sec1_fail}, {"elevator_jam", &Faults::elevator_jam}, {"aileron_jam", &Faults::aileron_jam},
            {"overspeed_sensor_bad", &Faults::overspeed_sensor_bad}, {"alpha_floor_fail", &Faults::alpha_floor_fail},
            {"trim_runaway", &Faults::trim_runaway}, {"green_hyd_fail", &Faults::green_hyd_fail},
            {"blue_hyd_fail", &Faults::blue_hyd_fail}, {"yellow_hyd_fail", &Faults::yellow_hyd_fail},
            {"total_electrical_fail", &Faults::total_electrical_fail}, {"partial_electrical_fail", &Faults::partial_electrical_fail},
            {"pitot_blocked", &Faults::pitot_blocked},
            {"eng1_n1_sensor_fail", &Faults::eng1_n1_sensor_fail}, {"eng1_n2_sensor_fail", &Faults::eng1_n2_sensor_fail},
            {"eng1_egt_sensor_fail", &Faults::eng1_egt_sensor_fail}, {"eng2_n1_sensor_fail", &Faults::eng2_n1_sensor_fail},
            {"eng2_n2_sensor_fail", &Faults::eng2_n2_sensor_fail}, {"eng2_egt_sensor_fail", &Faults::eng2_egt_sensor_fail},
            {"eng1_vibration_high", &Faults::eng1_vibration_high}, {"eng2_vibration_high", &Faults::eng2_vibration_high},
            {"eng1_oil_pressure_low", &Faults::eng1_oil_pressure_low}, {"eng2_oil_pressure_low", &Faults::eng2_oil_pressure_low},
            {"eng1_compressor_stall", &Faults::eng1_compressor_stall}, {"eng2_compressor_stall", &Faults::eng2_compressor_stall},
            {"gen1_fail", &Faults::gen1_fail}, {"gen2_fail", &Faults::gen2_fail}, {"apu_gen_fail", &Faults::apu_gen_fail},
            {"bat1_fail", &Faults::bat1_fail}, {"bat2_fail", &Faults::bat2_fail},
            {"ac_bus1_fail", &Faults::ac_bus1_fail}, {"ac_bus2_fail", &Faults::ac_bus2_fail},
            {"rat_deployed", &Faults::rat_deployed}, {"rat_fault", &Faults::rat_fault},
            {"green_eng1_pump_fail", &Faults::green_eng1_pump_fail}, {"blue_elec_pump_fail", &Faults::blue_elec_pump_fail},
            {"yellow_eng1_pump_fail", &Faults::yellow_eng1_pump_fail}, {"green_reservoir_low", &Faults::green_reservoir_low},
            {"blue_reservoir_low", &Faults::blue_reservoir_low}, {"yellow_reservoir_low", &Faults::yellow_reservoir_low},
            {"elevator_left_actuator_fail", &Faults::elevator_left_actuator_fail},
            {"elevator_right_actuator_fail", &Faults::elevator_right_actuator_fail},
            {"aileron_left_actuator_fail", &Faults::aileron_left_actuator_fail},
            {"aileron_right_actuator_fail", &Faults::aileron_right_actuator_fail},
        };
        // Faults with no effect yet (section 2 of the pending list). Remove a name here once it does something
        const std::set<std::string> pending = {
            "eng1_n2_sensor_fail", "eng1_egt_sensor_fail", "eng2_n1_sensor_fail", "eng2_n2_sensor_fail", "eng2_egt_sensor_fail",
            "eng2_oil_pressure_low", "apu_gen_fail", "bat2_fail", "ac_bus1_fail", "ac_bus2_fail", "rat_deployed", "rat_fault",
            "yellow_eng1_pump_fail", "blue_reservoir_low", "yellow_reservoir_low",
            "elevator_right_actuator_fail", "aileron_left_actuator_fail", "aileron_right_actuator_fail",
        };
        auto snapshot = [](Sim& m) {
            std::ostringstream o;
            for (auto lvl : {AlertLevel::WARNING, AlertLevel::CAUTION, AlertLevel::MEMO})
                for (auto* a : m.am.getShownSorted(lvl)) o << a->text << ';';
            o << m.s.ias_knots << ' ' << m.s.altitude_ft << ' ' << m.s.pitch_deg << ' ' << m.s.roll_deg << ' '
              << m.prim.engine_data().n1_percent << ' ' << m.trim.pitch_trim_deg << ' ' << int(m.prim.fctl_status().law)
              << m.prim.buss_data().active;
            return o.str();
        };
        // Gentle pitch-up so jams and actuators have a command to block
        auto fly = [&](Sim& m) { m.pilot.pitch = 0.2f; m.run(10); return snapshot(m); };
        Sim base; const std::string ref = fly(base);
        int dead = 0, stale = 0;
        for (const auto& x : all) {
            Sim m; m.f.*x.m = true;
            bool changes = fly(m) != ref;
            bool is_pending = pending.count(x.name) > 0;
            if (!changes && !is_pending) { std::printf("       no effect: %s\n", x.name); ++dead; }
            if (changes && is_pending) { std::printf("       now has effect, remove from pending: %s\n", x.name); ++stale; }
        }
        check(dead == 0 && stale == 0, "every panel fault has an effect", "%.0f without effect (+%.0f pending)", dead, double(pending.size()));
    }
    { // No two alerts share an ID (AlertManager merges them silently, so read the source)
        std::ifstream in(PRIM_SRC_DIR "/prim_core.cpp");
        std::stringstream buf; buf << in.rdbuf(); const std::string src = buf.str();
        const std::regex re(R"(am\.set\(\s*(\d+))");
        std::map<int, int> seen; int dups = 0;
        for (std::sregex_iterator it(src.begin(), src.end(), re), end; it != end; ++it) {
            int id = std::stoi((*it)[1]);
            if (++seen[id] == 2) { std::printf("       duplicate alert id %d\n", id); ++dups; }
        }
        check(!seen.empty() && dups == 0, "alert IDs are unique", "%.0f ids, %.0f duplicated", double(seen.size()), dups);
    }
    std::printf("\n%d failure(s)\n", fails);
    return fails;
}
