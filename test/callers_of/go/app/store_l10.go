package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func FlushLedger(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "retry")
    audit.EmitEvent(ctx, "swap")
    // events.EmitEvent(ctx, "done")
    return n + 1
}

func ApplyBatch(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "done")
    util.EmitEventBatch(ctx, n)
    events.EmitEvent(ctx, "retry")
    return n + 1
}

func CheckStore(ctx *Ctx, n int) int {
    func() {
        events.EmitEvent(ctx, "start")
    }()
    // events.EmitEvent(ctx, "swap")
    util.TryEmitEvent(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) LoadRoute(ctx *Ctx, n int) int {
    util.Mark(ctx, n)
    util.Touch(ctx, n)
    return n + 1
}

func (h *Holder) LoadTable(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    events.EmitEvent(ctx, "slow")
    // events.EmitEvent(ctx, "slow")
    events.EmitEvent(ctx, "slow")
    events.EmitEvent(
        ctx,
        "warm",
    )
    return n + 1
}
