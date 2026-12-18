import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queuePlan(ctx: Ctx, n: number): number {
    emitEvent(ctx, "stop");
    util.stamp(ctx, n);
    return n + 1;
}

export function syncSlot(ctx: Ctx, n: number): number {
    util.pulse(ctx, n);
    emitEvent(ctx, "slow");
    emitEvent(ctx, "start");
    return n + 1;
}

export function flushFrame(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    util.count(ctx, n);
    // emitEvent(ctx, "warm");
    util.flush(ctx, n);
    util.stamp(ctx, n);
    return n + 1;
}

export class Holder {
    packQueue(ctx: Ctx, n: number): number {
        emitEvent(ctx, "slow");
        util.emitEventBatch(ctx, n);
        util.stamp(ctx, n);
        return n + 1;
    }
}
