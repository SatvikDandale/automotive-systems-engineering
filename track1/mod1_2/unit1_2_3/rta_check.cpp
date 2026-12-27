// Mode 2 (Fill-in-the-Blanks): Module 6 Fixed-Point RTA Solver with Blocking B_i (Unit 1.2.3)
// Uses exact integer microseconds (no floating-point equality bugs!).
// Demonstrates how an 8 ms kernel spinlock blocking hazard breaks a 60%-utilization RT task set!

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

struct RtTask {
    std::string name;
    int64_t wcet_us;     // C_i: worst-case execution time (microseconds)
    int64_t period_us;   // T_i: period (microseconds)
    int64_t deadline_us; // D_i: relative deadline <= T_i (microseconds)
    int64_t blocking_us; // B_i: worst-case lower-priority blocking (e.g. 8 ms spinlock)
};

// Tasks must be ordered from HIGHEST priority (index 0) to LOWEST priority.
bool run_rta(const std::vector<RtTask>& tasks, const std::string& scenario) {
    double util = 0.0;
    for (const auto& t : tasks) {
        util += static_cast<double>(t.wcet_us) / static_cast<double>(t.period_us);
    }
    std::cout << "\n=== " << scenario << " (Total U = " << (util * 100.0) << "%) ===\n";

    bool all_ok = true;
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        const RtTask& ti = tasks[i];
        int64_t r_us = ti.wcet_us + ti.blocking_us;
        bool missed = (r_us > ti.deadline_us);

        while (!missed) {
            int64_t r_next_us = ti.wcet_us + ti.blocking_us;

            // Sum preemption interference from all higher-priority tasks j < i
            for (std::size_t j = 0; j < i; ++j) {
                // TODO 1: Add ceil(r_us / tasks[j].period_us) * tasks[j].wcet_us using exact
                //         integer ceiling division: ((r_us + T_j - 1) / T_j) * C_j
                r_next_us += /* TODO */;
            }

            // TODO 2: Check fixed point & deadline:
            //         - If r_next_us == r_us -> converged! break.
            //         - Update r_us = r_next_us;
            //         - If r_us > ti.deadline_us -> missed = true; break.
            /* TODO */
        }

        std::cout << "  " << ti.name
                  << " | C=" << (ti.wcet_us / 1000) << "ms"
                  << " B=" << (ti.blocking_us / 1000) << "ms"
                  << " D=" << (ti.deadline_us / 1000) << "ms"
                  << " -> WCRT R=" << (static_cast<double>(r_us) / 1000.0) << "ms"
                  << (missed ? "  [DEADLINE MISS!]" : "  [OK]") << '\n';
        if (missed) {
            all_ok = false;
        }
    }
    return all_ok;
}

int main() {
    // 3-task automotive control set: U = 3/10 + 4/20 + 4/40 = 0.30 + 0.20 + 0.10 = 60%
    std::vector<RtTask> clean = {
        {"T1_BrakeLoop", 3'000, 10'000, 10'000, 0},
        {"T2_SensorFus", 4'000, 20'000, 20'000, 0},
        {"T3_Telemetry", 4'000, 40'000, 40'000, 0},
    };
    run_rta(clean, "Baseline (B_i = 0 ms)");

    // T3 enters a bad driver holding spin_lock_irqsave for 8 ms (matches mock_sensor.c!)
    // Non-preemptible blocking by T3 affects BOTH higher-priority tasks T1 and T2.
    std::vector<RtTask> hazard = clean;
    hazard[0].blocking_us = 8'000;
    hazard[1].blocking_us = 8'000;
    run_rta(hazard, "Spinlock Hazard (B_1 = B_2 = 8 ms)");

    return 0;
}
