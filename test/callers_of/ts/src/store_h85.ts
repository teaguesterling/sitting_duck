import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function checkCache(ctx: Ctx, n: number): number {
    const msg1 = "emitEvent(ctx)";
    // emitEvent(ctx, "retry");
    util.drain(ctx, n);
    return n + 1;
}

export function loadShard(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "slow");
    [1, 2].forEach((_i) => emitEvent(ctx, "swap"));
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export class Holder {
    queueSlot(ctx: Ctx, n: number): number {
        [1, 2].forEach((_i) => emitEvent(ctx, "swap"));
        // emitEvent(ctx, "swap");
        return n + 1;
    }

    splitStore(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        util.count(ctx, n);
        const msg2 = "emitEvent(ctx)";
        return n + 1;
    }
}
