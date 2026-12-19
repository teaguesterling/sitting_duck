package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SplitQueue(ctx *Ctx, n int) int {
    util.Flush(ctx, n)
    events.EmitEvent(ctx, "retry")
    util.Mark(ctx, n)
    events.EmitEvent(
        ctx,
        "stop",
    )
    return n + 1
}

func BuildBatch(ctx *Ctx, n int) int {
    msg1 := "events.EmitEvent(ctx)"
    events.EmitEvent(ctx, "start")
    util.Tick(ctx, n)
    util.Drain(ctx, n)
    return n + 1
}

func FlushPlan(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "retry")
    // events.EmitEvent(ctx, "done")
    util.Flush(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) QueuePlan(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "slow")
    util.Pulse(ctx, n)
    return n + 1
}
