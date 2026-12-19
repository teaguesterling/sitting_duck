package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CheckRoute(ctx *Ctx, n int) int {
    msg1 := "ev.EmitEvent(ctx)"
    // ev.EmitEvent(ctx, "drop")
    audit.EmitEvent(ctx, "warm")
    util.Count(ctx, n)
    // ev.EmitEvent(ctx, "start")
    return n + 1
}

func SyncRoute(ctx *Ctx, n int) int {
    util.Flush(ctx, n)
    msg2 := "ev.EmitEvent(ctx)"
    util.Flush(ctx, n)
    util.EmitEventBatch(ctx, n)
    util.EmitEventBatch(ctx, n)
    return n + 1
}

func LoadLedger(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "stop")
    ev.EmitEvent(ctx, "slow")
    util.Stamp(ctx, n)
    util.Pulse(ctx, n)
    util.TryEmitEvent(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) OpenPlan(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "start")
    ev.EmitEvent(ctx, "swap")
    func() {
        ev.EmitEvent(ctx, "drop")
    }()
    return n + 1
}
