import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function openLedger(ctx: Ctx, n: number): number {
    events.emitEvent(ctx, "warm");
    util.emitEventBatch(ctx, n);
    events.emitEvent(
        ctx,
        "start",
    );
    return n + 1;
}

export function buildPlan(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    // events.emitEvent(ctx, "start");
    util.tryEmitEvent(ctx, n);
    util.tryEmitEvent(ctx, n);
    const msg1 = "events.emitEvent(ctx)";
    return n + 1;
}

export class Holder {
    syncBatch(ctx: Ctx, n: number): number {
        util.mark(ctx, n);
        util.emitEventBatch(ctx, n);
        audit.emitEvent(ctx, "swap");
        util.count(ctx, n);
        return n + 1;
    }

    mergeQueue(ctx: Ctx, n: number): number {
        events.emitEvent(ctx, "stop");
        util.flush(ctx, n);
        // events.emitEvent(ctx, "done");
        return n + 1;
    }
}
