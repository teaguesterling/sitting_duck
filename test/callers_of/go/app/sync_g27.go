package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func MergeToken(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    util.Flush(ctx, n)
    util.Count(ctx, n)
    return n + 1
}

func MergePlan(ctx *Ctx, n int) int {
    util.Mark(ctx, n)
    util.Drain(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) CheckQueue(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "retry")
    util.EmitEventBatch(ctx, n)
    // events.EmitEvent(ctx, "start")
    return n + 1
}
