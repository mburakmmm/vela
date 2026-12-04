#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use std::process::Command;
use std::sync::Mutex;
use std::time::{Duration, Instant};
use tauri::State;

struct BenchState {
    mode: String,
    origin: Instant,
    count: usize,
    last_ns: u64,
    first_ns: u64,
    end_ns: u64,
    lat_ns: Vec<u64>,
}

fn sample_tree_ps(root_pid: u32) -> (u64, u64, u64) {
    let script = format!(
        "ps -eo pid=,ppid=,rss= | awk -v root={} -v probe=$$ '{{p[$1]=$2; r[$1]=$3}} END {{for (i in p) {{if (i==probe || p[i]==probe) continue; c=i; ok=0; while (c>1) {{if (c==root) {{ok=1; break}} c=p[c]}} if (ok) {{t+=r[i]; if (i!=root) ch++}}}} print r[root], t, ch+0}}'",
        root_pid
    );
    let out = Command::new("/bin/sh").arg("-c").arg(script).output();
    if let Ok(o) = out {
        let text = String::from_utf8_lossy(&o.stdout);
        let nums: Vec<u64> = text
            .split_whitespace()
            .filter_map(|s| s.parse::<u64>().ok())
            .collect();
        if nums.len() >= 3 {
            return (nums[0], nums[1], nums[2]);
        }
    }
    (0, 0, 0)
}

#[tauri::command]
fn bench_mode(state: State<'_, Mutex<BenchState>>) -> String {
    state.lock().unwrap().mode.clone()
}

#[tauri::command]
fn bench_echo(d: String, state: State<'_, Mutex<BenchState>>) -> String {
    let mut st = state.lock().unwrap();
    let now = st.origin.elapsed().as_nanos() as u64;
    if st.count == 10 {
        st.first_ns = now;
    }
    if st.count > 10 && st.last_ns > 0 {
        let dt = now.saturating_sub(st.last_ns);
        st.lat_ns.push(dt);
        st.end_ns = now;
    }
    st.last_ns = now;
    st.count += 1;
    format!("{{\"ok\":true,\"len\":{}}}", d.len())
}

#[tauri::command]
fn bench_done(state: State<'_, Mutex<BenchState>>, app: tauri::AppHandle) -> String {
    let mode = state.lock().unwrap().mode.clone();
    if mode == "cold" {
        app.exit(0);
        return "{\"done\":true}".to_string();
    }
    let (mut sorted, first_ns, end_ns) = {
        let st = state.lock().unwrap();
        (st.lat_ns.clone(), st.first_ns, st.end_ns)
    };
    sorted.sort_unstable();
    let n = sorted.len();
    let p50 = if n > 0 { sorted[n * 50 / 100] / 1000 } else { 0 };
    let p95 = if n > 0 { sorted[n * 95 / 100] / 1000 } else { 0 };
    let p99 = if n > 0 { sorted[n * 99 / 100] / 1000 } else { 0 };
    let dur_ns = end_ns.saturating_sub(first_ns);
    let rps = if dur_ns > 0 { ((n as u128) * 1_000_000_000u128 / (dur_ns as u128)) as u64 } else { 0 };

    std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(1500));
        let (host_rss, tree_rss, child_procs) = sample_tree_ps(std::process::id());
        println!(
            "{{\"framework\":\"tauri\",\"ok\":{},\"samples\":{},\"ipc_1k_p50_us\":{},\"ipc_1k_p95_us\":{},\"ipc_1k_p99_us\":{},\"ipc_1k_rps\":{},\"host_rss_kib\":{},\"tree_rss_kib\":{},\"child_procs\":{}}}",
            if n >= 140 { "true" } else { "false" },
            n, p50, p95, p99, rps, host_rss, tree_rss, child_procs
        );
        app.exit(0);
    });

    "{\"done\":true}".to_string()
}

fn main() {
    let mode = if std::env::args().any(|a| a == "--mode=cold" || a == "cold") {
        "cold".to_string()
    } else {
        "bench".to_string()
    };

    let state = Mutex::new(BenchState {
        mode,
        origin: Instant::now(),
        count: 0,
        last_ns: 0,
        first_ns: 0,
        end_ns: 0,
        lat_ns: Vec::with_capacity(200),
    });

    tauri::Builder::default()
        .manage(state)
        .invoke_handler(tauri::generate_handler![bench_mode, bench_echo, bench_done])
        .run(tauri::generate_context!())
        .expect("error while running tauri bench");
}
