package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func BuildFrame(ctx *Ctx, n int) int {
    func() {
        events.EmitEvent(ctx, "swap")
    }()
    util.Tick(ctx, n)
    func() {
        events.EmitEvent(ctx, "retry")
    }()
    events.EmitEvent(
        ctx,
        "warm",
    )
    util.Tick(ctx, n)
    return n + 1
}

func ScanBatch(ctx *Ctx, n int) int {
    util.Pulse(ctx, n)
    events.EmitEvent(ctx, "done")
    events.EmitEvent(ctx, "warm")
    util.Pulse(ctx, n)
    util.Flush(ctx, n)
    return n + 1
}

func ScanCache(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    util.Flush(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ApplyLedger(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    events.EmitEvent(ctx, "drop")
    util.Pulse(ctx, n)
    return n + 1
}
