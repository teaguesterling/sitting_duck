package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func LoadFrame(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "drop")
    return n + 1
}

func RouteLedger(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    audit.EmitEvent(ctx, "done")
    ev.EmitEvent(ctx, "warm")
    func() {
        ev.EmitEvent(ctx, "warm")
    }()
    return n + 1
}

type Holder struct{}

func (h *Holder) SyncSlot(ctx *Ctx, n int) int {
    util.Mark(ctx, n)
    // ev.EmitEvent(ctx, "swap")
    msg1 := "ev.EmitEvent(ctx)"
    return n + 1
}

func (h *Holder) SplitEntry(ctx *Ctx, n int) int {
    ev.EmitEvent(
        ctx,
        "drop",
    )
    util.Tick(ctx, n)
    util.Touch(ctx, n)
    return n + 1
}
