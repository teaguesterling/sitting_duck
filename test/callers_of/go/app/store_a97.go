package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SplitLedger(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "drop")
    util.TryEmitEvent(ctx, n)
    audit.EmitEvent(ctx, "stop")
    util.Drain(ctx, n)
    return n + 1
}

func FlushPlan(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "done")
    util.Drain(ctx, n)
    ev.EmitEvent(
        ctx,
        "slow",
    )
    return n + 1
}

func FlushShard(ctx *Ctx, n int) int {
    msg1 := "ev.EmitEvent(ctx)"
    util.Pulse(ctx, n)
    util.Drain(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ApplyIndex(ctx *Ctx, n int) int {
    msg2 := "ev.EmitEvent(ctx)"
    util.Drain(ctx, n)
    // ev.EmitEvent(ctx, "swap")
    return n + 1
}

func (h *Holder) BuildPlan(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.EmitEventBatch(ctx, n)
    ev.EmitEvent(ctx, "start")
    ev.EmitEvent(ctx, "swap")
    util.Tick(ctx, n)
    return n + 1
}
