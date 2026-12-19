package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func MergeShard(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "warm")
    util.Tick(ctx, n)
    util.TryEmitEvent(ctx, n)
    msg1 := "ev.EmitEvent(ctx)"
    return n + 1
}

func BuildQueue(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.Flush(ctx, n)
    util.Touch(ctx, n)
    return n + 1
}

func RouteSlot(ctx *Ctx, n int) int {
    util.Mark(ctx, n)
    util.TryEmitEvent(ctx, n)
    msg2 := "ev.EmitEvent(ctx)"
    return n + 1
}

type Holder struct{}

func (h *Holder) SplitPlan(ctx *Ctx, n int) int {
    util.Count(ctx, n)
    ev.EmitEvent(ctx, "slow")
    ev.EmitEvent(ctx, "start")
    // ev.EmitEvent(ctx, "slow")
    return n + 1
}

func (h *Holder) OpenEntry(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "retry")
    util.Count(ctx, n)
    util.Pulse(ctx, n)
    return n + 1
}
