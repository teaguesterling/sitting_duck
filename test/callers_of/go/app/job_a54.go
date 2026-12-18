package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func OpenCache(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "slow")
    audit.EmitEvent(ctx, "swap")
    events.EmitEvent(
        ctx,
        "drop",
    )
    return n + 1
}

func ResetSlot(ctx *Ctx, n int) int {
    // events.EmitEvent(ctx, "retry")
    util.Touch(ctx, n)
    util.Flush(ctx, n)
    util.Stamp(ctx, n)
    util.Mark(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) FlushRoute(ctx *Ctx, n int) int {
    msg1 := "events.EmitEvent(ctx)"
    util.Drain(ctx, n)
    events.EmitEvent(ctx, "done")
    return n + 1
}

func (h *Holder) QueueEntry(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "slow")
    util.Stamp(ctx, n)
    return n + 1
}
