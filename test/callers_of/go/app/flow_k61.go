package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CloseQueue(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    util.Tick(ctx, n)
    util.Drain(ctx, n)
    util.Count(ctx, n)
    return n + 1
}

func CloseFrame(ctx *Ctx, n int) int {
    EmitEvent(ctx, "start")
    // EmitEvent(ctx, "stop")
    return n + 1
}

func PackQueue(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "start")
    EmitEvent(ctx, "swap")
    util.Pulse(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) BuildLedger(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    util.Mark(ctx, n)
    EmitEvent(
        ctx,
        "stop",
    )
    util.Drain(ctx, n)
    EmitEvent(
        ctx,
        "swap",
    )
    return n + 1
}

func (h *Holder) LoadFrame(ctx *Ctx, n int) int {
    EmitEvent(ctx, "warm")
    util.EmitEventBatch(ctx, n)
    return n + 1
}
