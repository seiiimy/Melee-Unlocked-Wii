#!/usr/bin/env python3
"""TEST FIXTURE ONLY: Melee Unlocked's fake YouGame site (tools/yougame_fake/fake_site.py,
rooms and tickets as Melee Unlocked's own tests use them) plus the routes the
native online library uses that it lacks: OAuth device code and refresh
(/oauth/game-client, /oauth/device_authorization, /oauth/token) and the build
lookup (/api/native/builds/by-file). A device code is approved on its second
poll, as if the player typed it on a phone. Never the real site.

usage: yg_fixture.py MU_CHECKOUT --portfile F [--known SHA256 ...]
"""
import hashlib, json, secrets, sys, time
from urllib.parse import parse_qs

mu = sys.argv[1]
sys.argv = [sys.argv[0]] + sys.argv[2:]
sys.path.insert(0, mu + '/tools/yougame_fake')
import fake_site  # noqa: E402

DROP_AFTER = None   # --drop-room-after S: each room socket's first connection is cut after S seconds
if '--drop-room-after' in sys.argv:
    i = sys.argv.index('--drop-room-after')
    DROP_AFTER = float(sys.argv[i + 1])
    del sys.argv[i:i + 2]
dropped = set()
KNOWN = set()
if '--known' in sys.argv:
    i = sys.argv.index('--known')
    KNOWN = set(sys.argv[i + 1:])
    sys.argv = sys.argv[:i]

devices = {}   # device_code -> {'user': str, 'polls': int}
refresh = {}   # refresh token -> user dict
serial = [0]

orig_route = fake_site.Handler.route


def new_user():
    serial[0] += 1
    n = serial[0]
    return {'id': f'user-wii{n}', 'email': f'wii{n}@test', 'code': f'WII#{n}', 'name': f'Wii{n}'}


def tokens(user):
    s = fake_site.STATE
    access = 'acc-' + secrets.token_hex(8)
    ref = 'ref-' + secrets.token_hex(16)
    with s.lock:
        s.users[access] = user
    refresh[ref] = user
    return {'access_token': access, 'refresh_token': ref, 'expires_in': 3600, 'token_type': 'bearer'}


def route(self, method, path, query, headers, body):
    s = fake_site.STATE
    form = {k: v[0] for k, v in parse_qs(body or '').items()}
    if path == '/oauth/game-client':
        s.log(route='game-client', game=query.get('game'))
        return 200, {'client_id': 'cid-' + query.get('game', '')}
    if path == '/oauth/device_authorization' and method == 'POST':
        dc = secrets.token_hex(12)
        devices[dc] = {'polls': 0, 'user': new_user()}
        s.log(route='device-authorization', client=form.get('client_id'))
        return 200, {'device_code': dc, 'user_code': 'TEST-' + dc[:4].upper(), 'verification_uri': 'http://fixture/device',
                     'verification_uri_complete': 'http://fixture/device?c=' + dc, 'expires_in': 600, 'interval': 1}
    if path == '/oauth/token' and method == 'POST':
        g = form.get('grant_type', '')
        if g == 'urn:ietf:params:oauth:grant-type:device_code':
            d = devices.get(form.get('device_code', ''))
            if not d:
                return 400, {'error': 'expired_token'}
            d['polls'] += 1
            if d['polls'] < 2:
                return 400, {'error': 'authorization_pending'}
            del devices[form['device_code']]
            s.log(route='device-approved', user=d['user']['id'])
            return 200, tokens(d['user'])
        if g == 'refresh_token':
            u = refresh.pop(form.get('refresh_token', ''), None)   # rotates: the old one is spent
            s.log(route='refresh', ok=bool(u))
            return (200, tokens(u)) if u else (400, {'error': 'invalid_grant'})
        return 400, {'error': 'unsupported_grant_type'}
    if path == '/api/native/builds/by-file':
        sha = query.get('sha256', '')
        s.log(route='by-file', slug=query.get('slug'), sha=sha, version=query.get('version'))
        if sha in KNOWN:
            return 200, {'build_id': 'build-' + sha[:8]}
        return 404, {'error': 'Not found'}
    if path == '/api/multiplayer/code' and s.user_for(headers):
        u = s.user_for(headers)
        return 200, {'code': u['code'], 'name': u['name'], 'account': u['id']}
    return orig_route(self, method, path, query, headers, body)


orig_ws = fake_site.Handler.websocket


def websocket(self, sock, path, query, headers):
    key = (path, query.get('ticket', ''))
    if DROP_AFTER is not None and path.startswith('/room/') and key not in dropped:
        dropped.add(key)
        import socket as so, threading

        def cut():
            fake_site.STATE.log(route='fixture-drop', path=path)
            try:
                sock.shutdown(so.SHUT_RDWR)
            except OSError:
                pass
        threading.Timer(DROP_AFTER, cut).start()
    return orig_ws(self, sock, path, query, headers)


fake_site.Handler.route = route
fake_site.Handler.websocket = websocket
fake_site.main()
