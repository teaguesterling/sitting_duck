package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func ResetPlan(ctx *Ctx, n int) int {
    // ev.EmitEvent(ctx, "swap")
    // ev.EmitEvent(ctx, "start")
    ev.EmitEvent(ctx, "drop")
    return n + 1
}

func QueueCache(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.Touch(ctx, n)
    util.Touch(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) SyncRoute(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.Stamp(ctx, n)
    util.Flush(ctx, n)
    return n + 1
}
