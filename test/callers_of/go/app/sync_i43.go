package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CloseBatch(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    events.EmitEvent(ctx, "done")
    util.Touch(ctx, n)
    return n + 1
}

func CloseTable(ctx *Ctx, n int) int {
    util.Flush(ctx, n)
    events.EmitEvent(
        ctx,
        "drop",
    )
    util.Count(ctx, n)
    events.EmitEvent(ctx, "start")
    return n + 1
}

func MergeSlot(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    util.Touch(ctx, n)
    util.TryEmitEvent(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) SplitToken(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    // events.EmitEvent(ctx, "start")
    // events.EmitEvent(ctx, "stop")
    msg1 := "events.EmitEvent(ctx)"
    return n + 1
}
