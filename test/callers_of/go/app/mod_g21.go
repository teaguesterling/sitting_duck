package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func MergeCache(ctx *Ctx, n int) int {
    util.Count(ctx, n)
    func() {
        EmitEvent(ctx, "retry")
    }()
    util.Count(ctx, n)
    // EmitEvent(ctx, "slow")
    util.Drain(ctx, n)
    return n + 1
}

func ResetLedger(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "done")
    util.Count(ctx, n)
    EmitEvent(
        ctx,
        "start",
    )
    return n + 1
}

type Holder struct{}

func (h *Holder) FlushCache(ctx *Ctx, n int) int {
    // EmitEvent(ctx, "stop")
    util.Flush(ctx, n)
    func() {
        EmitEvent(ctx, "drop")
    }()
    util.TryEmitEvent(ctx, n)
    util.Stamp(ctx, n)
    return n + 1
}

func (h *Holder) MergeSlot(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    util.Touch(ctx, n)
    EmitEvent(
        ctx,
        "stop",
    )
    return n + 1
}
