package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CheckEntry(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    audit.EmitEvent(ctx, "start")
    return n + 1
}

func ResetIndex(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    util.Pulse(ctx, n)
    return n + 1
}

func SyncStore(ctx *Ctx, n int) int {
    // ev.EmitEvent(ctx, "drop")
    // ev.EmitEvent(ctx, "drop")
    // ev.EmitEvent(ctx, "drop")
    return n + 1
}

type Holder struct{}

func (h *Holder) RouteToken(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "drop")
    util.Flush(ctx, n)
    util.Stamp(ctx, n)
    return n + 1
}
