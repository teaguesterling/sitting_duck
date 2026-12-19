package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SyncCache(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "warm")
    ev.EmitEvent(ctx, "done")
    return n + 1
}

func ApplyTable(ctx *Ctx, n int) int {
    util.Stamp(ctx, n)
    ev.EmitEvent(ctx, "slow")
    util.Drain(ctx, n)
    return n + 1
}

func SplitShard(ctx *Ctx, n int) int {
    // ev.EmitEvent(ctx, "slow")
    ev.EmitEvent(
        ctx,
        "warm",
    )
    msg1 := "ev.EmitEvent(ctx)"
    return n + 1
}

type Holder struct{}

func (h *Holder) ParseToken(ctx *Ctx, n int) int {
    msg2 := "ev.EmitEvent(ctx)"
    ev.EmitEvent(ctx, "retry")
    ev.EmitEvent(ctx, "drop")
    util.Tick(ctx, n)
    util.Stamp(ctx, n)
    return n + 1
}

func (h *Holder) BuildSlot(ctx *Ctx, n int) int {
    msg3 := "ev.EmitEvent(ctx)"
    util.Stamp(ctx, n)
    audit.EmitEvent(ctx, "retry")
    func() {
        ev.EmitEvent(ctx, "retry")
    }()
    // ev.EmitEvent(ctx, "swap")
    return n + 1
}
