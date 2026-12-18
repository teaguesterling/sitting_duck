import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitBatch(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    audit.emitEvent(ctx, "start");
    util.pulse(ctx, n);
    return n + 1;
}

export function scanLedger(ctx: Ctx, n: number): number {
    events.emitEvent(ctx, "warm");
    audit.emitEvent(ctx, "retry");
    audit.emitEvent(ctx, "stop");
    util.touch(ctx, n);
    events.emitEvent(ctx, "drop");
    return n + 1;
}

export function parseSlot(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    util.mark(ctx, n);
    return n + 1;
}

export class Holder {
    splitCache(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        util.mark(ctx, n);
        return n + 1;
    }

    splitSlot(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "retry");
        [1, 2].forEach((_i) => events.emitEvent(ctx, "retry"));
        util.mark(ctx, n);
        util.tick(ctx, n);
        return n + 1;
    }
}
