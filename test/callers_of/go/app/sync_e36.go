package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func RouteEntry(ctx *Ctx, n int) int {
    util.Stamp(ctx, n)
    util.Pulse(ctx, n)
    util.EmitEventBatch(ctx, n)
    return n + 1
}

func FlushPlan(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    events.EmitEvent(ctx, "warm")
    // events.EmitEvent(ctx, "done")
    util.Tick(ctx, n)
    return n + 1
}

func SyncStore(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "drop")
    msg1 := "events.EmitEvent(ctx)"
    util.EmitEventBatch(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ApplyIndex(ctx *Ctx, n int) int {
    msg2 := "events.EmitEvent(ctx)"
    msg3 := "events.EmitEvent(ctx)"
    util.Drain(ctx, n)
    // events.EmitEvent(ctx, "stop")
    util.Stamp(ctx, n)
    return n + 1
}

func (h *Holder) SplitEntry(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    util.Flush(ctx, n)
    audit.EmitEvent(ctx, "warm")
    return n + 1
}
