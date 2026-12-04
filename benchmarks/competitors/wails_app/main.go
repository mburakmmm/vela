package main

import (
	"context"
	"embed"
	"fmt"
	"os"
	"os/exec"
	"sort"
	"strconv"
	"strings"
	"sync"
	"time"

	"github.com/wailsapp/wails/v2"
	"github.com/wailsapp/wails/v2/pkg/options"
	"github.com/wailsapp/wails/v2/pkg/options/assetserver"
	"github.com/wailsapp/wails/v2/pkg/runtime"
)

//go:embed all:frontend/dist
var assets embed.FS

type App struct {
	ctx     context.Context
	mode    string
	mu      sync.Mutex
	count   int
	lastNs  int64
	firstNs int64
	endNs   int64
	latNs   []int64
	origin  time.Time
}

func NewApp(mode string) *App {
	return &App{
		mode:   mode,
		origin: time.Now(),
		latNs:  make([]int64, 0, 200),
	}
}

func (a *App) startup(ctx context.Context) {
	a.ctx = ctx
}

func (a *App) BenchMode() string {
	return a.mode
}

func (a *App) BenchEcho(d string) string {
	now := time.Since(a.origin).Nanoseconds()
	a.mu.Lock()
	if a.count == 10 {
		a.firstNs = now
	}
	if a.count > 10 && a.lastNs > 0 {
		a.latNs = append(a.latNs, now-a.lastNs)
		a.endNs = now
	}
	a.lastNs = now
	a.count++
	a.mu.Unlock()
	return fmt.Sprintf(`{"ok":true,"len":%d}`, len(d))
}

func sampleTreePs(rootPid int) (int, int, int) {
	script := fmt.Sprintf("ps -eo pid=,ppid=,rss= | awk -v root=%d -v probe=$$ '{p[$1]=$2; r[$1]=$3} END {for (i in p) {if (i==probe || p[i]==probe) continue; c=i; ok=0; while (c>1) {if (c==root) {ok=1; break} c=p[c]} if (ok) {t+=r[i]; if (i!=root) ch++}} print r[root], t, ch+0}'", rootPid)
	out, err := exec.Command("/bin/sh", "-c", script).Output()
	if err != nil {
		return 0, 0, 0
	}
	fields := strings.Fields(strings.TrimSpace(string(out)))
	if len(fields) < 3 {
		return 0, 0, 0
	}
	h, _ := strconv.Atoi(fields[0])
	t, _ := strconv.Atoi(fields[1])
	c, _ := strconv.Atoi(fields[2])
	return h, t, c
}

func (a *App) BenchDone() string {
	if a.mode == "cold" {
		go func() {
			time.Sleep(5 * time.Millisecond)
			runtime.Quit(a.ctx)
		}()
		return `{"done":true}`
	}

	a.mu.Lock()
	sorted := make([]int64, len(a.latNs))
	copy(sorted, a.latNs)
	firstNs := a.firstNs
	endNs := a.endNs
	a.mu.Unlock()

	sort.Slice(sorted, func(i, j int) bool { return sorted[i] < sorted[j] })
	n := len(sorted)
	var p50, p95, p99 int64
	if n > 0 {
		p50 = sorted[n*50/100] / 1000
		p95 = sorted[n*95/100] / 1000
		p99 = sorted[n*99/100] / 1000
	}
	durNs := endNs - firstNs
	var rps int64
	if durNs > 0 {
		rps = int64(n) * 1000000000 / durNs
	}

	go func() {
		time.Sleep(1500 * time.Millisecond)
		hrss, trss, ch := sampleTreePs(os.Getpid())
		fmt.Printf(`{"framework":"wails","ok":%v,"samples":%d,"ipc_1k_p50_us":%d,"ipc_1k_p95_us":%d,"ipc_1k_p99_us":%d,"ipc_1k_rps":%d,"host_rss_kib":%d,"tree_rss_kib":%d,"child_procs":%d}`+"\n",
			n >= 140, n, p50, p95, p99, rps, hrss, trss, ch)
		runtime.Quit(a.ctx)
	}()
	return `{"done":true}`
}

func main() {
	mode := "bench"
	for _, arg := range os.Args[1:] {
		if arg == "--mode=cold" || arg == "cold" {
			mode = "cold"
		}
	}
	app := NewApp(mode)
	err := wails.Run(&options.App{
		Title:       "Wails Bench",
		Width:       480,
		Height:      320,
		StartHidden: true,
		AssetServer: &assetserver.Options{
			Assets: assets,
		},
		OnStartup: app.startup,
		Bind: []interface{}{
			app,
		},
	})
	if err != nil {
		os.Exit(1)
	}
}
