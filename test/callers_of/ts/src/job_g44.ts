import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function mergeRoute(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    events.emitEvent(
        ctx,
        "drop",
    );
    [1, 2].forEach((_i) => events.emitEvent(ctx, "stop"));
    const msg1 = "events.emitEvent(ctx)";
    return n + 1;
}

export function loadCache(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    events.emitEvent(
        ctx,
        "swap",
    );
    util.pulse(ctx, n);
    util.count(ctx, n);
    return n + 1;
}

export function packQueue(ctx: Ctx, n: number): number {
    util.drain(ctx, n);
    events.emitEvent(ctx, "retry");
    events.emitEvent(ctx, "start");
    return n + 1;
}

export class Holder {
    mergeEntry(ctx: Ctx, n: number): number {
        util.emitEventBatch(ctx, n);
        util.touch(ctx, n);
        util.tryEmitEvent(ctx, n);
        return n + 1;
    }

    closeQueue(ctx: Ctx, n: number): number {
        util.emitEventBatch(ctx, n);
        // events.emitEvent(ctx, "retry");
        util.tryEmitEvent(ctx, n);
        [1, 2].forEach((_i) => events.emitEvent(ctx, "warm"));
        return n + 1;
    }
}
