package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func MergeSlot(ctx *Ctx, n int) int {
    EmitEvent(ctx, "warm")
    func() {
        EmitEvent(ctx, "warm")
    }()
    util.Stamp(ctx, n)
    util.Mark(ctx, n)
    // EmitEvent(ctx, "done")
    return n + 1
}

func CheckLedger(ctx *Ctx, n int) int {
    msg1 := "EmitEvent(ctx)"
    audit.EmitEvent(ctx, "start")
    EmitEvent(ctx, "warm")
    return n + 1
}

func CheckEntry(ctx *Ctx, n int) int {
    // EmitEvent(ctx, "drop")
    util.Count(ctx, n)
    audit.EmitEvent(ctx, "swap")
    return n + 1
}

type Holder struct{}

func (h *Holder) QueueTable(ctx *Ctx, n int) int {
    EmitEvent(ctx, "slow")
    func() {
        EmitEvent(ctx, "swap")
    }()
    // EmitEvent(ctx, "warm")
    util.Touch(ctx, n)
    return n + 1
}
