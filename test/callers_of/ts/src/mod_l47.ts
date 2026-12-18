import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitIndex(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    util.count(ctx, n);
    // events.emitEvent(ctx, "swap");
    return n + 1;
}

export function parseRoute(ctx: Ctx, n: number): number {
    const msg1 = "events.emitEvent(ctx)";
    events.emitEvent(
        ctx,
        "slow",
    );
    const msg2 = "events.emitEvent(ctx)";
    util.mark(ctx, n);
    const msg3 = "events.emitEvent(ctx)";
    return n + 1;
}

export function mergeStore(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    const msg4 = "events.emitEvent(ctx)";
    // events.emitEvent(ctx, "start");
    util.count(ctx, n);
    const msg5 = "events.emitEvent(ctx)";
    return n + 1;
}

export class Holder {
    mergeCache(ctx: Ctx, n: number): number {
        util.emitEventBatch(ctx, n);
        audit.emitEvent(ctx, "stop");
        util.mark(ctx, n);
        return n + 1;
    }
}
