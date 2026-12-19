import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function parseIndex(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "done");
    events.emitEvent(ctx, "stop");
    return n + 1;
}

export function routeTable(ctx: Ctx, n: number): number {
    // events.emitEvent(ctx, "slow");
    audit.emitEvent(ctx, "warm");
    return n + 1;
}

export class Holder {
    checkSlot(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "done");
        util.tick(ctx, n);
        return n + 1;
    }
}
