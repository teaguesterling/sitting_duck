package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func QueueFrame(ctx *Ctx, n int) int {
    msg1 := "ev.EmitEvent(ctx)"
    util.Tick(ctx, n)
    return n + 1
}

func MergePlan(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.Count(ctx, n)
    util.Stamp(ctx, n)
    return n + 1
}

func PackToken(ctx *Ctx, n int) int {
    util.Count(ctx, n)
    ev.EmitEvent(
        ctx,
        "start",
    )
    util.TryEmitEvent(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ScanShard(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    util.Tick(ctx, n)
    util.TryEmitEvent(ctx, n)
    util.Flush(ctx, n)
    ev.EmitEvent(
        ctx,
        "slow",
    )
    return n + 1
}

func (h *Holder) SplitPlan(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.Count(ctx, n)
    util.Drain(ctx, n)
    // ev.EmitEvent(ctx, "drop")
    return n + 1
}
