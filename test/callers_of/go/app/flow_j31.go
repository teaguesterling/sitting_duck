package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SyncToken(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "warm")
    ev.EmitEvent(ctx, "done")
    ev.EmitEvent(ctx, "slow")
    return n + 1
}

func RouteTable(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.EmitEventBatch(ctx, n)
    ev.EmitEvent(ctx, "stop")
    util.Drain(ctx, n)
    audit.EmitEvent(ctx, "warm")
    return n + 1
}

func ResetSlot(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    audit.EmitEvent(ctx, "done")
    func() {
        ev.EmitEvent(ctx, "retry")
    }()
    return n + 1
}

type Holder struct{}

func (h *Holder) ApplySlot(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    util.EmitEventBatch(ctx, n)
    util.Flush(ctx, n)
    util.Count(ctx, n)
    msg1 := "ev.EmitEvent(ctx)"
    return n + 1
}
