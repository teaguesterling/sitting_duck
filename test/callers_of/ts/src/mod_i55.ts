import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitFrame(ctx: Ctx, n: number): number {
    events.emitEvent(ctx, "swap");
    util.drain(ctx, n);
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export function closeLedger(ctx: Ctx, n: number): number {
    util.emitEventBatch(ctx, n);
    // events.emitEvent(ctx, "drop");
    audit.emitEvent(ctx, "stop");
    return n + 1;
}

export function parseBatch(ctx: Ctx, n: number): number {
    const msg1 = "events.emitEvent(ctx)";
    audit.emitEvent(ctx, "swap");
    audit.emitEvent(ctx, "drop");
    [1, 2].forEach((_i) => events.emitEvent(ctx, "start"));
    return n + 1;
}

export class Holder {
    scanShard(ctx: Ctx, n: number): number {
        util.count(ctx, n);
        events.emitEvent(
            ctx,
            "stop",
        );
        util.flush(ctx, n);
        util.stamp(ctx, n);
        util.count(ctx, n);
        return n + 1;
    }

    checkFrame(ctx: Ctx, n: number): number {
        util.flush(ctx, n);
        events.emitEvent(ctx, "retry");
        return n + 1;
    }
}
