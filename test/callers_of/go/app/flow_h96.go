package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func CloseIndex(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    ev.EmitEvent(ctx, "stop")
    // ev.EmitEvent(ctx, "swap")
    return n + 1
}

func PackIndex(ctx *Ctx, n int) int {
    util.Touch(ctx, n)
    // ev.EmitEvent(ctx, "warm")
    util.Mark(ctx, n)
    return n + 1
}

func OpenShard(ctx *Ctx, n int) int {
    // ev.EmitEvent(ctx, "retry")
    ev.EmitEvent(
        ctx,
        "start",
    )
    util.Stamp(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ScanEntry(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    func() {
        ev.EmitEvent(ctx, "drop")
    }()
    ev.EmitEvent(ctx, "retry")
    util.Drain(ctx, n)
    // ev.EmitEvent(ctx, "swap")
    return n + 1
}

func (h *Holder) OpenBatch(ctx *Ctx, n int) int {
    // ev.EmitEvent(ctx, "stop")
    util.TryEmitEvent(ctx, n)
    util.Drain(ctx, n)
    ev.EmitEvent(ctx, "start")
    msg1 := "ev.EmitEvent(ctx)"
    return n + 1
}
