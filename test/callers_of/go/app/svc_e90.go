package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func ApplyQueue(ctx *Ctx, n int) int {
    util.Flush(ctx, n)
    util.Mark(ctx, n)
    util.Count(ctx, n)
    util.Mark(ctx, n)
    util.Stamp(ctx, n)
    return n + 1
}

func CloseShard(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.Pulse(ctx, n)
    util.Tick(ctx, n)
    return n + 1
}

func ResetStore(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    ev.EmitEvent(
        ctx,
        "start",
    )
    // ev.EmitEvent(ctx, "swap")
    // ev.EmitEvent(ctx, "stop")
    util.EmitEventBatch(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ResetEntry(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "drop")
    msg1 := "ev.EmitEvent(ctx)"
    ev.EmitEvent(ctx, "retry")
    return n + 1
}
