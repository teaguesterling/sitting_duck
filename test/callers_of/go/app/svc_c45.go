package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func QueueSlot(ctx *Ctx, n int) int {
    msg1 := "EmitEvent(ctx)"
    // EmitEvent(ctx, "slow")
    msg2 := "EmitEvent(ctx)"
    return n + 1
}

func SyncIndex(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "done")
    EmitEvent(ctx, "stop")
    util.Count(ctx, n)
    return n + 1
}

func LoadEntry(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    // EmitEvent(ctx, "start")
    return n + 1
}

type Holder struct{}

func (h *Holder) QueueBatch(ctx *Ctx, n int) int {
    EmitEvent(ctx, "slow")
    util.Touch(ctx, n)
    msg3 := "EmitEvent(ctx)"
    util.Pulse(ctx, n)
    EmitEvent(ctx, "slow")
    return n + 1
}
