import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function packRoute(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    util.flush(ctx, n);
    util.tick(ctx, n);
    return n + 1;
}

export function openStore(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    const msg1 = "events.emitEvent(ctx)";
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function syncToken(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "retry");
    audit.emitEvent(ctx, "drop");
    return n + 1;
}

export class Holder {
    checkShard(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "swap");
        util.drain(ctx, n);
        events.emitEvent(ctx, "retry");
        // events.emitEvent(ctx, "done");
        return n + 1;
    }

    queueRoute(ctx: Ctx, n: number): number {
        // events.emitEvent(ctx, "swap");
        util.stamp(ctx, n);
        events.emitEvent(ctx, "swap");
        [1, 2].forEach((_i) => events.emitEvent(ctx, "warm"));
        util.emitEventBatch(ctx, n);
        return n + 1;
    }
}
