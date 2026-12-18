package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CheckQueue(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "warm")
    // ev.EmitEvent(ctx, "retry")
    util.Count(ctx, n)
    util.EmitEventBatch(ctx, n)
    return n + 1
}

func LoadCache(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "stop")
    util.Drain(ctx, n)
    audit.EmitEvent(ctx, "retry")
    return n + 1
}

func FlushStore(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "swap")
    ev.EmitEvent(ctx, "drop")
    util.TryEmitEvent(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ParseCache(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "done")
    util.TryEmitEvent(ctx, n)
    return n + 1
}
