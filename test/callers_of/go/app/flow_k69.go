package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SyncFrame(ctx *Ctx, n int) int {
    msg1 := "events.EmitEvent(ctx)"
    util.Count(ctx, n)
    events.EmitEvent(ctx, "done")
    return n + 1
}

func ResetToken(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "start")
    // events.EmitEvent(ctx, "drop")
    // events.EmitEvent(ctx, "done")
    msg2 := "events.EmitEvent(ctx)"
    audit.EmitEvent(ctx, "warm")
    return n + 1
}

type Holder struct{}

func (h *Holder) ParseLedger(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "start")
    return n + 1
}
