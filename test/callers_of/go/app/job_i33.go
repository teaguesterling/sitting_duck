package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func LoadBatch(ctx *Ctx, n int) int {
    util.Stamp(ctx, n)
    // events.EmitEvent(ctx, "drop")
    util.Flush(ctx, n)
    return n + 1
}

func RouteCache(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.Stamp(ctx, n)
    util.Tick(ctx, n)
    return n + 1
}

func PackToken(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.Tick(ctx, n)
    func() {
        events.EmitEvent(ctx, "stop")
    }()
    util.Pulse(ctx, n)
    util.Pulse(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) OpenToken(ctx *Ctx, n int) int {
    util.Stamp(ctx, n)
    // events.EmitEvent(ctx, "warm")
    return n + 1
}

func (h *Holder) ScanStore(ctx *Ctx, n int) int {
    // events.EmitEvent(ctx, "stop")
    // events.EmitEvent(ctx, "done")
    util.Drain(ctx, n)
    return n + 1
}
