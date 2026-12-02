/*
 * X17.5 host worker fixture. Run with node tests/host/test_cm_pci_route.js.
 * The fixture reads the production function bodies and supplies HAL,
 * PCI.VXD, logging and diagnostic stubs. No driver or emulator is built.
 */
'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(__dirname, '../../src/wdm/cm');
const worker = fs.readFileSync(path.join(root, 'rdcu_cm_cfgwk.c'), 'ascii');
const cfgmg = fs.readFileSync(path.join(root, 'rdcu_cm_cfgmg.c'), 'ascii');

function body(source, name) {
    const header = new RegExp('^(?:static )?\\w+ ' + name + '\\([^;{}]*\\)\\s*\\{', 'm');
    const match = header.exec(source);
    assert.ok(match, name);
    // The tested functions use no braces in their comments or strings.
    let depth = 1;
    for (let i = match.index + match[0].length; i < source.length; i++) {
        if (source[i] === '{') depth++;
        if (source[i] === '}') depth--;
        if (depth === 0) return source.slice(match.index + match[0].length, i);
    }
    assert.fail('unterminated function ' + name);
}

function cSubset(source) {
    // The selected bodies share JS control flow. Translate only their
    // scalar declarations, C member access, constants and thunk casts.
    return source.replace(/\/\*[\s\S]*?\*\//g, '')
        .replace(/\bULONG (\w+);/g, 'let $1;')
        .replace(/->/g, '.')
        .replace(/&w\.Cfgmg/g, 'w.Cfgmg')
        .replace(/\(BOOLEAN\)|\(VOID\)/g, '')
        .replace(/\(\(CMG_FN[34]\)cmgThunk\(([^)]*)\)\)/g, 'cmgThunk($1)')
        .replace(/\b(0x[0-9a-f]+|\d+)UL\b/gi, '$1')
        .replace(/\bTRUE\b/g, 'true')
        .replace(/\bFALSE\b/g, 'false');
}

const guard = body(worker, 'cmWkPciRoute');
const route = cSubset(guard.replace('ULONG id;', 'let answer = {};')
    .replace('&id', 'answer').replace(/\bid\b/g, 'answer.value'));

// Negative control: PCI.VXD still reads the ID, but every mismatch latches.
const transient = /if \(!CmCfgmgPciOpen\(([^;]*?)\) &&[^;]*?return false;\s*\}/;
assert.match(route, transient);
const oldRoute = route.replace(transient, 'CmCfgmgPciOpen($1);');

const number = body(worker, 'cmWkNumber');
const before = number.indexOf('    if (!cmWkPciRoute');
const after = number.indexOf('    complete =', before);
assert.ok(before >= 0 && after > before, 'worker numbering gate');
const numberGate = cSubset(number.slice(before, after));

const workerWith = route => new Function('stubs', `
    const {cmWkCfgRead, cmWkLog, cmWkDiag, cmgThunk} = stubs;
    const XHCI_TBT_CFG_ID = 0, NULL = null;
    const CMG_T_PCI_READ = 0, CMG_T_PCI_WRITE = 1;
    const CMG_PCI_BUS = bdf => bdf >> 8 & 255;
    const CMG_PCI_DEVFN = bdf => bdf & 255;
    function cmWkIdAnswers(id) {${cSubset(body(worker, 'cmWkIdAnswers'))}}
    function CmCfgmgPciOpen(cfg, bdf, halId) {${cSubset(body(cfgmg, 'CmCfgmgPciOpen'))}}
    function CmCfgmgPciWrite(cfg, bdf, offset, value) {${cSubset(body(cfgmg, 'CmCfgmgPciWrite'))}}
    function cmWkPciRoute(w, bdf) {${route}}
    return (w, bdf) => {
        ${numberGate}
        return CmCfgmgPciWrite(w.Cfgmg, bdf, 0x18, 0x050403);
    };
`);

const bdf = 0x0200;
const real = 0x24231b21;
const different = 0x24261b21;
const pciRoute = workerWith(route);
const fixture = (hal, vxd, run = pciRoute) => {
    const log = [], diag = [], writes = [], calls = [];
    const state = {Cfgmg: {Open: 1, PciOpen: 0, PciGuard: 0}, PciRefused: 0};
    const numberAttempt = run({
        cmWkCfgRead(where, offset, answer) {
            assert.deepEqual([where, offset], [bdf, 0]);
            assert.ok(hal.length, 'unexpected HAL read');
            calls.push('HAL');
            answer.value = hal.shift();
            return answer.value !== null;
        },
        cmgThunk(cfg, which) {
            assert.equal(cfg, state.Cfgmg);
            if (which === 0) {
                return (bus, devfn, offset) => {
                    assert.deepEqual([bus, devfn, offset], [2, 0, 0]);
                    assert.ok(vxd.length, 'unexpected PCI.VXD read');
                    calls.push('PCI.VXD');
                    return vxd.shift();
                };
            }
            return (bus, devfn, offset, value) => writes.push([bus, devfn, offset, value]);
        },
        cmWkLog(w, name, value) {
            assert.equal(w, state);
            log.push([name, value]);
        },
        cmWkDiag(w, where, result, tries, flags) {
            assert.equal(w, state);
            diag.push([where, result, tries, flags, state.Cfgmg.PciGuard]);
        }
    });
    return {state, log, diag, writes, calls, attempt: () => numberAttempt(state, bdf)};
};

{
    const f = fixture([real], [different]);
    assert.equal(f.attempt(), undefined);
    assert.equal(f.attempt(), undefined);
    assert.equal(f.state.PciRefused, 1);
    assert.equal(f.state.Cfgmg.PciOpen, 0);
    assert.deepEqual(f.calls, ['HAL', 'PCI.VXD']);
    assert.deepEqual(f.log, [['cm.brnum.9x.pci-refused', different]]);
    assert.deepEqual(f.diag, [[bdf, null, 0, 2, different]]);
    assert.deepEqual(f.writes, []);
}

for (const unready of [0xffffffff, 0x1b21ffff, 0x24230001]) {
    const f = fixture([real, real], [unready, real]);
    assert.equal(f.attempt(), undefined);
    assert.equal(f.state.PciRefused, 0);
    assert.equal(f.state.Cfgmg.PciOpen, 0);
    assert.deepEqual(f.writes, []);
    assert.deepEqual(f.log, []);
    assert.equal(f.attempt(), true);
    assert.deepEqual(f.calls, ['HAL', 'PCI.VXD', 'HAL', 'PCI.VXD']);
    assert.deepEqual(f.log, [['cm.brnum.9x.pci-open', real]]);
    assert.deepEqual(f.diag, []);
    assert.deepEqual(f.writes, [[2, 0, 0x18, 0x050403]]);
}

for (const unready of [null, 0xffffffff]) {
    const f = fixture([unready, real], [real]);
    assert.equal(f.attempt(), undefined);
    assert.deepEqual(f.calls, ['HAL']);
    assert.deepEqual(f.writes, []);
    assert.equal(f.attempt(), true);
    assert.deepEqual(f.calls, ['HAL', 'HAL', 'PCI.VXD']);
    assert.deepEqual(f.writes, [[2, 0, 0x18, 0x050403]]);
}

{
    const f = fixture([real, real], [0xffffffff, real], workerWith(oldRoute));
    assert.equal(f.attempt(), undefined);
    assert.equal(f.attempt(), undefined);
    assert.equal(f.state.PciRefused, 1, 'old guard must latch the transient response');
    assert.deepEqual(f.calls, ['HAL', 'PCI.VXD'], 'old guard must skip the later good reads');
    assert.deepEqual(f.writes, []);
}

console.log('PASS X17.5 worker PCI.VXD route (6 scenarios and the old guard control)');
