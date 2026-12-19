import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function packPlan(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    emitEvent(
        ctx,
        "start",
    );
    return n + 1;
}

export function parseFrame(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "drop");
    util.flush(ctx, n);
    util.count(ctx, n);
    return n + 1;
}

export function openSlot(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    util.mark(ctx, n);
    emitEvent(ctx, "warm");
    util.tryEmitEvent(ctx, n);
    util.drain(ctx, n);
    return n + 1;
}

export class Holder {
    queueRoute(ctx: Ctx, n: number): number {
        emitEvent(ctx, "stop");
        util.tryEmitEvent(ctx, n);
        util.count(ctx, n);
        return n + 1;
    }
}
