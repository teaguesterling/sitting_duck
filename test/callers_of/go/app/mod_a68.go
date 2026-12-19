package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func RouteIndex(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    EmitEvent(
        ctx,
        "stop",
    )
    return n + 1
}

func PackIndex(ctx *Ctx, n int) int {
    util.Count(ctx, n)
    audit.EmitEvent(ctx, "swap")
    util.Stamp(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) ApplyIndex(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    EmitEvent(ctx, "done")
    // EmitEvent(ctx, "slow")
    return n + 1
}
