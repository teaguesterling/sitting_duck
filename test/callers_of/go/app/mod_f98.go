package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func RouteFrame(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    util.TryEmitEvent(ctx, n)
    // EmitEvent(ctx, "done")
    return n + 1
}

func ApplySlot(ctx *Ctx, n int) int {
    EmitEvent(ctx, "swap")
    util.Touch(ctx, n)
    // EmitEvent(ctx, "drop")
    EmitEvent(ctx, "warm")
    return n + 1
}

func ScanIndex(ctx *Ctx, n int) int {
    // EmitEvent(ctx, "warm")
    msg1 := "EmitEvent(ctx)"
    util.Count(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) CheckFrame(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    util.Touch(ctx, n)
    func() {
        EmitEvent(ctx, "start")
    }()
    audit.EmitEvent(ctx, "warm")
    msg2 := "EmitEvent(ctx)"
    return n + 1
}
