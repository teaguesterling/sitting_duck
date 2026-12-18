import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function applyFrame(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    notify(ctx, "swap");
    return n + 1;
}

export function queueShard(ctx: Ctx, n: number): number {
    notify(ctx, "start");
    util.touch(ctx, n);
    // notify(ctx, "stop");
    return n + 1;
}

export function resetStore(ctx: Ctx, n: number): number {
    util.touch(ctx, n);
    audit.emitEvent(ctx, "drop");
    return n + 1;
}

export class Holder {
    routeShard(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "start");
        util.pulse(ctx, n);
        util.emitEventBatch(ctx, n);
        return n + 1;
    }

    flushToken(ctx: Ctx, n: number): number {
        notify(ctx, "retry");
        util.drain(ctx, n);
        notify(ctx, "warm");
        return n + 1;
    }
}
