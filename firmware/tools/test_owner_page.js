// Test the actual embedded sign-in script with synthetic credentials only.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '../src/web.cpp'), 'utf8');
const script = source.match(/<script>([\s\S]*?)<\/script>/)[1];
const secret = 'maple-river-lantern-coffee42';

async function exercise(hostname, accepted, scope) {
    const nodes = new Map();
    const calls = [];
    const timers = [];
    let cleared = false;
    const node = selector => {
        if (!nodes.has(selector)) nodes.set(selector, {hidden: selector === '#protected', textContent: '', value: ''});
        return nodes.get(selector);
    };
    const context = {
        URLSearchParams,
        location: {hostname, pathname: '/', hash: '#u=owner&p=' + secret + (scope ? '&s='+scope : '')},
        history: {replaceState(_state, _title, url) {assert.equal(url, '/'); cleared = true;}},
        document: {querySelector: node, activeElement: {id: ''}},
        btoa: text => Buffer.from(text, 'latin1').toString('base64'),
        setInterval: callback => timers.push(callback),
        confirm: () => false,
        fetch: async (url, options) => {
            assert(cleared, 'Clear credentials from address/history before a request');
            assert.equal(url, '/api/status');
            assert.equal(options.credentials, 'omit');
            assert.equal(options.headers.Authorization, 'Basic ' + Buffer.from('owner:' + secret).toString('base64'));
            calls.push(url);
            return {ok: accepted, json: async () => ({ssid: 'Test', ip: '192.168.4.1', version: 'test', peer_online: false, peer: {}, setup: 'Ready', ota: 'Idle', progress: 0, allow: true})};
        },
    };
    vm.runInNewContext(script, context);
    await new Promise(resolve => setImmediate(resolve));
    if ((hostname === '192.168.4.1' && (!scope || scope==='setup')) || (hostname !== '192.168.4.1' && scope==='owner')) {
        assert.equal(calls.length, 1);
        assert.equal(node('#protected').hidden, !accepted);
        assert.equal(node('#signin').hidden, accepted);
        if (!accepted) {
            await timers[0]();
            assert.equal(calls.length, 1, 'Do not retry a rejected password every refresh');
        }
    } else {
        assert.equal(calls.length, 0, 'Setup QR credential must not be sent on the LAN interface');
        const form = {username: {value: 'owner'}, password: {value: secret}};
        node('#login').onsubmit({preventDefault() {}, target: form});
        await new Promise(resolve => setImmediate(resolve));
        assert.equal(calls.length, 1);
        assert.equal(form.password.value, '');
        assert.equal(node('#protected').hidden, false);
    }
}
(async () => {
    await exercise('gc-s3.local', true, 'owner');
    await exercise('192.168.0.148', true, 'owner');
    await exercise('192.168.4.1', true, 'setup');
    await exercise('192.168.4.1', true);
    await exercise('192.168.4.1', false);
    await exercise('192.168.0.148', true);
    console.log('Owner page passed: fragment login, manual login, rejection, address clearing and interface separation');
})().catch(error => {console.error(error); process.exitCode = 1;});
