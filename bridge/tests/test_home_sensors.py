"""Sensor tile: WHS1 frame, the reading bands, the configurable endpoint/scope, and the /v1/home route checks."""
import asyncio
import json
import struct
import unittest
import zlib

import aiohttp
from aiohttp import web
from aiohttp.test_utils import TestClient, TestServer

from waveshare_bridge import home_sensors as hs
from waveshare_bridge import live_bridge as bridge
from tests.support import TOKEN, live_sample, authorizer

AUTH = {'Authorization': 'Bearer ' + TOKEN}
READINGS = {'temperature': {'value': 23.4, 'age_s': 4}, 'humidity': {'value': 64.0, 'age_s': 4},
            'pressure': {'value': 1013.6, 'age_s': 4}, 'pm1': {'value': 3, 'age_s': 4},
            'pm25': {'value': 40, 'age_s': 4}, 'pm10': None}


class FrameTests(unittest.TestCase):
    def test_round_trip_values_status_and_age(self):
        state, rows = hs.decode_frame(hs.encode_frame(hs.ST_OK, READINGS))
        self.assertEqual(state, hs.ST_OK)
        self.assertEqual(rows['temperature'], (23.4, hs.GOOD, 4))
        self.assertEqual(rows['humidity'], (64.0, hs.MEDIUM, 4))     # 60 < 64 <= 70
        self.assertEqual(rows['pressure'], (1013.6, hs.GOOD, 4))
        self.assertEqual(rows['pm25'], (40.0, hs.BAD, 4))            # > 35.4
        self.assertEqual(rows['pm10'], (None, hs.UNKNOWN, None))
        self.assertEqual(len(hs.encode_frame(hs.ST_OK, READINGS)), hs.FRAME_SIZE)

    def test_thresholds_match_the_documented_bands(self):
        # home_sensors.status boundaries (docs/SETUP.md), inclusive
        cases = [('temperature', 18, 0), ('temperature', 26, 0), ('temperature', 26.1, 1), ('temperature', 14.9, 2),
                 ('humidity', 30, 0), ('humidity', 70, 1), ('humidity', 70.1, 2),
                 ('pressure', 1025, 0), ('pressure', 985, 1), ('pressure', 984, 2),
                 ('pm25', 9.0, 0), ('pm25', 35.4, 1), ('pm25', 35.5, 2), ('pm1', 10, 1),
                 ('pm10', 54, 0), ('pm10', 154, 1), ('pm10', 155, 2)]
        for key, value, want in cases:
            self.assertEqual(hs.status(key, value), want, (key, value))

    def test_stale_or_malformed_readings_are_unknown(self):
        bad = {'temperature': {'value': 23.0, 'age_s': 600}, 'humidity': {'value': 'x'}, 'pressure': {'value': True},
               'pm1': {'value': 1e9}, 'pm25': {'value': 5, 'age_s': -1}, 'pm10': 'nope'}
        _, rows = hs.decode_frame(hs.encode_frame(hs.ST_OK, bad))
        self.assertEqual(rows['temperature'][:2], (None, hs.UNKNOWN))
        for key in ('humidity', 'pressure', 'pm1', 'pm10'):
            self.assertEqual(rows[key], (None, hs.UNKNOWN, None), key)
        self.assertEqual(rows['pm25'], (5.0, hs.GOOD, None))

    def test_non_ok_state_carries_no_values(self):
        for state in (hs.ST_SETUP, hs.ST_UNREACHABLE, hs.ST_REFUSED):
            got, rows = hs.decode_frame(hs.encode_frame(state, READINGS))
            self.assertEqual(got, state)
            self.assertTrue(all(v == (None, hs.UNKNOWN, None) for v in rows.values()))

    def test_crc_guards_the_frame(self):
        frame = bytearray(hs.encode_frame(hs.ST_OK, READINGS))
        frame[9] ^= 1
        with self.assertRaises(ValueError):
            hs.decode_frame(bytes(frame))
        self.assertEqual(struct.unpack('<I', bytes(frame[-4:]))[0], zlib.crc32(hs.encode_frame(hs.ST_OK, READINGS)[:-4]))


class FakeCredentials:
    def __init__(self):
        self.minted = 0
        self.invalidated = 0

    async def token(self):
        self.minted += 1
        return 'machine-token-%d' % self.minted

    def rejected(self):
        self.invalidated += 1
        return True

    def accepted(self):
        pass


GATEWAY_BODY = {'now': 1790606174, 'sensors': {
    'temperature': {'state': '25.4', 'at': 1790606170}, 'humidity': {'state': '75.1', 'at': 1790606172},
    'pressure': {'state': '995.5', 'at': 1790606172}, 'pm1': {'state': '22', 'at': 1790606160},
    'pm25': {'state': '30', 'at': 1790606116}, 'pm10': {'state': 'unavailable', 'at': 1790606138}}}


class GatewayServer:
    """A fake auth-proxy edge answering only GET /api/waveshare-sensors (forward-auth bearer check)."""

    def __init__(self, body=None, status=200, refuse_first=False, write_status=200, takes=True):
        self.body = body if body is not None else GATEWAY_BODY
        self.status, self.refuse_first, self.requests = status, refuse_first, []
        self.write_status, self.takes, self.writes = write_status, takes, []

    def app(self):
        async def sensor(request):
            self.requests.append((request.method, request.path, request.query_string,
                                  request.headers.get('Authorization'), request.headers.get('Host'),
                                  request.headers.get('X-Forwarded-Proto'), request.headers.get('Cookie')))
            if self.refuse_first and len(self.requests) == 1:
                return web.Response(status=401)
            return web.json_response(self.body, status=self.status)
        async def choose(request):
            self.writes.append((request.query_string, request.headers.get('X-Waveshare-Mode'), await request.read(),
                                request.headers.get('Authorization'), request.headers.get('Host'),
                                request.headers.get('X-Forwarded-Proto')))
            if self.refuse_first and len(self.requests) + len(self.writes) == 1:
                return web.Response(status=401)
            if self.write_status == 200 and self.takes:
                self.body = {**self.body, 'mode': {**self.body['mode'], 'state': request.headers['X-Waveshare-Mode']}}
            return web.json_response([], status=self.write_status)
        app = web.Application()
        app.router.add_get('/api/waveshare-sensors', sensor)
        app.router.add_post('/api/waveshare-sensors', choose)
        return app


class SourceTests(unittest.IsolatedAsyncioTestCase):
    async def source(self, gateway, host='example.com'):
        self.server = TestServer(gateway.app(), host='127.0.0.1')
        await self.server.start_server()
        self.session = aiohttp.ClientSession()
        self.creds = FakeCredentials()
        resource = {'resource_url': f'http://127.0.0.1:{self.server.port}/api/waveshare-sensors', 'resource_host_header': host}
        return hs.HomeSource(resource, self.creds, self.session, log=lambda *_: None)

    async def asyncTearDown(self):
        await self.session.close()
        await self.server.close()

    async def test_a_steady_reading_is_not_stale(self):
        # PM1 = 0 for five hours: HA's last_updated is old but the sensor is live (HA would
        # report 'unavailable' after expire_after of silence). The sensor itself shows 0,
        # so the tile must too.
        body = {'now': 1790606174, 'sensors': {
            'temperature': {'state': '25.9', 'at': 1790606174 - 441},
            'humidity': {'state': '75.4', 'at': 1790606170},
            'pressure': {'state': '997.5', 'at': 1790606170},
            'pm1': {'state': '0', 'at': 1790606174 - 18658},
            'pm25': {'state': '1', 'at': 1790606174 - 114},
            'pm10': {'state': '1', 'at': 1790606174 - 114}}}
        source = await self.source(GatewayServer(body))
        state, rows = hs.decode_frame(await source.frame())
        self.assertEqual(state, hs.ST_OK)
        self.assertEqual({k: v[0] for k, v in rows.items()},
                         {'temperature': 25.9, 'humidity': 75.4, 'pressure': 997.5,
                          'pm1': 0.0, 'pm25': 1.0, 'pm10': 1.0})

    async def test_reads_the_gateway_route_with_the_bearer_token(self):
        gateway = GatewayServer()
        source = await self.source(gateway)
        state, rows = hs.decode_frame(await source.frame())
        self.assertEqual(state, hs.ST_OK)
        self.assertEqual(rows['temperature'], (25.4, hs.GOOD, None))
        self.assertEqual(rows['humidity'], (75.1, hs.BAD, None))
        self.assertEqual(rows['pressure'], (995.5, hs.MEDIUM, None))
        self.assertEqual(rows['pm25'], (30.0, hs.MEDIUM, None))
        self.assertEqual(rows['pm10'], (None, hs.UNKNOWN, None))       # 'unavailable'
        self.assertEqual(gateway.requests,
                         [('GET', '/api/waveshare-sensors', '', 'Bearer machine-token-1', 'example.com', 'https', None)])
        await source.frame()
        self.assertEqual(len(gateway.requests), 1)     # cached

    async def test_refused_token_is_retried_once_fresh_then_reported(self):
        gateway = GatewayServer(refuse_first=True)
        source = await self.source(gateway)
        self.assertEqual(hs.decode_frame(await source.frame())[0], hs.ST_OK)
        self.assertEqual((self.creds.invalidated, [r[3] for r in gateway.requests]),
                         (1, ['Bearer machine-token-1', 'Bearer machine-token-2']))
        await self.asyncTearDown()
        source = await self.source(GatewayServer(status=401))
        self.assertEqual(hs.decode_frame(await source.frame())[0], hs.ST_REFUSED)

    async def test_bad_or_down_gateway_is_unreachable(self):
        for gateway in (GatewayServer(status=503), GatewayServer(body={'available': False}),
                        GatewayServer(body={'now': 'x', 'sensors': {}})):
            source = await self.source(gateway)
            self.assertEqual(hs.decode_frame(await source.frame())[0], hs.ST_UNREACHABLE)
            await self.asyncTearDown()
        self.server = TestServer(web.Application(), host='127.0.0.1')
        await self.server.start_server()
        self.session = aiohttp.ClientSession()


HOUSE = ['Home', 'Night', 'Away', 'Dog']


def with_mode(state='Home', options=HOUSE, **more):
    return {**GATEWAY_BODY, 'mode': {'state': state, 'options': options, **more}}


class ModeFrameTests(unittest.TestCase):
    """WHS2 = WHS1 and the house modes: only a board that asks for it gets it."""

    def test_round_trip(self):
        frame = hs.encode_frame2(hs.ST_OK, READINGS, (('Home', 'Night', 'Away', 'Dog'), 1))
        self.assertEqual((len(frame), frame[:5], frame[7]), (hs.FRAME2_SIZE, b'WHS2\x02', 4))
        state, rows, modes = hs.decode_frame2(frame)
        self.assertEqual((state, modes), (hs.ST_OK, (('Home', 'Night', 'Away', 'Dog'), 1)))
        self.assertEqual(rows, hs.decode_frame(hs.encode_frame(hs.ST_OK, READINGS))[1])   # the same readings

    def test_without_modes_or_without_a_reading(self):
        for state, modes in ((hs.ST_OK, None), (hs.ST_REFUSED, (('Home', 'Night'), 0)), (hs.ST_UNREACHABLE, None)):
            got, _, seen = hs.decode_frame2(hs.encode_frame2(state, READINGS, modes))
            self.assertEqual((got, seen), (state, None))

    def test_unknown_current_mode(self):
        self.assertEqual(hs.decode_frame2(hs.encode_frame2(hs.ST_OK, {}, (('Home', 'Night'), None)))[2], (('Home', 'Night'), None))

    def test_the_old_frame_did_not_change(self):
        # a board from before the modes refuses a frame whose eighth byte is not 0
        frame = hs.encode_frame(hs.ST_OK, READINGS)
        self.assertEqual((len(frame), frame[:8]), (48, b'WHS1\x01\x00\x06\x00'))

    def test_what_counts_as_a_mode(self):
        cases = [({'state': 'Home', 'options': HOUSE}, (tuple(HOUSE), 0)),
                 ({'state': 'Dog', 'options': HOUSE}, (tuple(HOUSE), 3)),
                 ({'state': 'unavailable', 'options': HOUSE}, (tuple(HOUSE), None)),
                 ({'options': HOUSE}, (tuple(HOUSE), None)),
                 # left out: too long for a stop, not plain ASCII, twice, not text, blank, spaces around it
                 ({'state': 'Night', 'options': ['Home', 'Night', 'Twelve chars', 'Caf\u00e9', 'Night', 7, '', ' x', 'a\nb']}, (('Home', 'Night'), 1)),
                 ({'state': 'H', 'options': list('ABCDEFGH')}, (tuple('ABCDEF'), None)),   # six stops at most
                 ({'state': 'Home', 'options': ['Home']}, None),                          # nothing to choose
                 ({'state': 'Home', 'options': 'Home'}, None), ({'state': 'Home'}, None), ('Home', None), (None, None)]
        for mode, want in cases:
            self.assertEqual(hs._modes({'mode': mode}), want, mode)
        self.assertIsNone(hs._modes({}))


class ModeTests(unittest.IsolatedAsyncioTestCase):
    source = SourceTests.source
    asyncTearDown = SourceTests.asyncTearDown

    async def test_the_modes_come_with_the_readings(self):
        gateway = GatewayServer(with_mode('Night'))
        source = await self.source(gateway)
        state, rows, modes = hs.decode_frame2(await source.frame(2))
        self.assertEqual((state, rows['temperature'][0], modes), (hs.ST_OK, 25.4, (tuple(HOUSE), 1)))
        self.assertEqual(hs.decode_frame(await source.frame())[1]['temperature'][0], 25.4)
        self.assertEqual(len(gateway.requests), 1)     # one reading for both frames

    async def test_an_endpoint_without_modes(self):
        source = await self.source(GatewayServer())
        self.assertIsNone(hs.decode_frame2(await source.frame(2))[2])
        self.assertEqual(await source.set_mode('Night'), (422, None))

    async def test_sets_one_of_the_modes_and_answers_what_the_house_says(self):
        gateway = GatewayServer(with_mode('Home'))
        source = await self.source(gateway)
        await source.frame(2)
        status, frame = await source.set_mode('Away')
        self.assertEqual((status, hs.decode_frame2(frame)[2]), (200, (tuple(HOUSE), 2)))
        self.assertEqual(gateway.writes, [('', 'Away', b'', 'Bearer machine-token-2', 'example.com', 'https')])
        self.assertEqual(hs.decode_frame2(await source.frame(2))[2], (tuple(HOUSE), 2))
        self.assertEqual(len(gateway.requests), 2)     # before, and once after: never the cached mode

    async def test_right_after_a_restart_it_reads_the_modes_first(self):
        gateway = GatewayServer(with_mode('Home'))
        source = await self.source(gateway)
        self.assertEqual((await source.set_mode('Dog'))[0], 200)
        self.assertEqual(([w[1] for w in gateway.writes], len(gateway.requests)), (['Dog'], 2))

    async def test_only_a_mode_of_the_house_goes_out(self):
        gateway = GatewayServer(with_mode('Home'))
        source = await self.source(gateway)
        for name in ('Party', 'home', 'Home ', '', 'Night\r\nX-Evil: 1', 'N' * 300):
            self.assertEqual(await source.set_mode(name), (422, None), name)
        self.assertEqual(gateway.writes, [])

    async def test_the_house_keeps_another_mode(self):
        source = await self.source(GatewayServer(with_mode('Home'), takes=False))
        status, frame = await source.set_mode('Night')
        self.assertEqual((status, hs.decode_frame2(frame)[2]), (200, (tuple(HOUSE), 0)))   # the board shows what is so

    async def test_refused_or_failed(self):
        for write_status, want in ((401, 403), (403, 403), (400, 502), (405, 502), (500, 502)):
            gateway = GatewayServer(with_mode('Home'), write_status=write_status)
            source = await self.source(gateway)
            self.assertEqual(await source.set_mode('Night'), (want, None), write_status)
            self.assertEqual(len(gateway.writes), 2 if want == 403 else 1)     # a fresh token once, and no second try otherwise
            self.assertEqual(hs.decode_frame2(await source.frame(2))[2], (tuple(HOUSE), 0))
            await self.asyncTearDown()
        source = await self.source(GatewayServer(with_mode('Home')))
        await source.frame(2)
        await self.server.close()
        self.assertEqual(await source.set_mode('Night'), (502, None))

    async def test_an_expired_token_is_renewed_once(self):
        gateway = GatewayServer(with_mode('Home'))
        source = await self.source(gateway)
        await source.frame(2)
        gateway.refuse_first, gateway.requests = True, []
        self.assertEqual((await source.set_mode('Night'))[0], 200)
        self.assertEqual([w[3] for w in gateway.writes], ['Bearer machine-token-2', 'Bearer machine-token-3'])


class EdgeTests(unittest.IsolatedAsyncioTestCase):
    """What the endpoint does to the request: redirects, size, chunks, and a slow choosing."""

    async def start(self, app):
        self.servers = getattr(self, 'servers', [])
        server = TestServer(app, host='127.0.0.1')
        await server.start_server()
        self.servers.append(server)
        return server

    async def source(self, app):
        server = await self.start(app)
        self.session = aiohttp.ClientSession()
        self.clock = [0.0]
        resource = {'resource_url': f'http://127.0.0.1:{server.port}/api/waveshare-sensors', 'resource_host_header': 'example.com'}
        return hs.HomeSource(resource, FakeCredentials(), self.session, mono=lambda: self.clock[0], log=lambda *_: None)

    async def asyncTearDown(self):
        await self.session.close()
        for server in self.servers:
            await server.close()

    async def other_host(self):
        seen = []
        async def any_request(request):
            seen.append((request.method, request.headers.get('Authorization')))
            return web.json_response(with_mode())
        app = web.Application()
        app.router.add_route('*', '/{tail:.*}', any_request)
        return seen, await self.start(app)

    async def test_a_redirect_is_not_followed_and_the_bearer_stays_home(self):
        seen, other = await self.other_host()
        for status in (301, 302, 307, 308):
            answer_get = [False]
            async def route(request):
                if request.method == 'GET' and answer_get[0]:
                    return web.json_response(with_mode())
                return web.Response(status=status, headers={'Location': f'http://127.0.0.1:{other.port}/x'})
            app = web.Application()
            app.router.add_route('*', '/api/waveshare-sensors', route)
            source = await self.source(app)
            self.assertEqual(hs.decode_frame2(await source.frame(2))[0], hs.ST_UNREACHABLE, status)     # GET redirected
            answer_get[0] = True
            self.clock[0] += 100
            self.assertEqual(await source.set_mode('Night'), (502, None), status)     # POST redirected
            await self.session.close()
        self.assertEqual(seen, [])

    async def test_a_body_over_the_limit_is_refused(self):
        for pad, want in ((65536 - len(json.dumps(with_mode())) - 12, hs.ST_OK), (65536, hs.ST_UNREACHABLE)):
            body = json.dumps({**with_mode(), 'pad': 'x' * max(0, pad)}).encode()
            async def big(request, body=body):
                return web.Response(body=body, content_type='application/json')
            app = web.Application()
            app.router.add_get('/api/waveshare-sensors', big)
            source = await self.source(app)
            self.assertEqual(hs.decode_frame2(await source.frame(2))[0], want, len(body))
            await self.session.close()

    async def test_a_body_in_several_chunks_is_read_to_the_end(self):
        body = json.dumps(with_mode('Night')).encode()
        async def chunked(request):
            response = web.StreamResponse(headers={'Content-Type': 'application/json'})
            await response.prepare(request)
            for cut in range(0, len(body), 100):
                await response.write(body[cut:cut + 100])
                await asyncio.sleep(0.02)
            return response
        app = web.Application()
        app.router.add_get('/api/waveshare-sensors', chunked)
        source = await self.source(app)
        state, rows, modes = hs.decode_frame2(await source.frame(2))
        self.assertEqual((state, rows['temperature'][0], modes), (hs.ST_OK, 25.4, (tuple(HOUSE), 1)))

    async def test_a_slow_choosing_does_not_hold_up_the_readings(self):
        gateway, release, arrived = GatewayServer(with_mode('Home')), asyncio.Event(), asyncio.Event()
        async def sensor(request):
            return web.json_response(gateway.body)
        async def slow(request):
            arrived.set()
            await release.wait()
            gateway.body = {**gateway.body, 'mode': {**gateway.body['mode'], 'state': request.headers['X-Waveshare-Mode']}}
            gateway.writes.append(request.headers['X-Waveshare-Mode'])
            return web.Response(status=204)
        app = web.Application()
        app.router.add_get('/api/waveshare-sensors', sensor)
        app.router.add_post('/api/waveshare-sensors', slow)
        source = await self.source(app)
        await source.frame(2)
        first = asyncio.ensure_future(source.set_mode('Night'))
        await asyncio.wait_for(arrived.wait(), 5)
        second = asyncio.ensure_future(source.set_mode('Away'))
        self.clock[0] += 100     # the cache has run out: the frame is a new reading, while the POST waits
        state, _, modes = hs.decode_frame2(await asyncio.wait_for(source.frame(2), 2))
        self.assertEqual((state, modes), (hs.ST_OK, (tuple(HOUSE), 0)))
        await asyncio.sleep(0.05)
        self.assertEqual(gateway.writes, [])      # the second choosing waits for the first
        release.set()
        status, frame = await asyncio.wait_for(first, 5)
        self.assertEqual((status, hs.decode_frame2(frame)[2]), (200, (tuple(HOUSE), 1)))
        self.assertEqual((await asyncio.wait_for(second, 5))[0], 200)
        self.assertEqual(gateway.writes, ['Night', 'Away'])
        self.assertEqual(hs.decode_frame2(await source.frame(2))[2], (tuple(HOUSE), 2))     # never the reading from before


class ClientFileTests(unittest.TestCase):
    def write(self, value):
        import os
        import tempfile
        d = tempfile.mkdtemp()
        path = os.path.join(d, 'home-client.json')
        with open(path, 'w') as f:
            json.dump(value, f)
        os.chmod(path, 0o600)
        return path

    BASE = {'token_endpoint': 'http://127.0.0.1/api/oidc/token', 'token_host_header': 'auth.example.com',
            'client_id': 'waveshare-home', 'client_secret': 's' * 64, 'scope': 'authelia.bearer.authz',
            'audience': 'https://example.com/api/waveshare-sensors',
            'resource_url': 'http://127.0.0.1/api/waveshare-sensors', 'resource_host_header': 'example.com'}

    def test_valid_file(self):
        config, resource = hs.load_home_client(self.write(self.BASE))
        self.assertEqual((config['client_id'], config['scope']), ('waveshare-home', 'authelia.bearer.authz'))
        self.assertEqual(resource, {'resource_url': 'http://127.0.0.1/api/waveshare-sensors', 'resource_host_header': 'example.com'})

    def test_refuses_other_scopes_paths_and_hosts(self):
        for change in ({'scope': 'hermes.sessions.read'}, {'scope': 'openid'}, {'scope': 'ha.read offline_access'},
                       {'scope': 'ha read'.replace(' ', '\t')}, {'scope': 'a  b'}, {'scope': ' '.join(['s%d' % i for i in range(9)])},
                       {'scope': 7}, {'command_scope': 'x.y'},
                       {'resource_url': 'http://10.0.0.5/api/waveshare-sensors'}, {'resource_url': 'https://example.com'},
                       {'resource_url': 'https://example.com/'}, {'resource_url': 'ftp://example.com/api/x'},
                       {'resource_url': 'https://user:pw@example.com/api/x'}, {'resource_url': 'https://example.com/api/x#f'},
                       {'resource_url': 'https://example.com/api/waveshare-sensors?x=1'}, {'resource_host_header': 'a b'}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                hs.load_home_client(self.write({**self.BASE, **change}))

    def test_endpoint_path_and_host_are_configuration(self):
        # No path or hostname is built in: any https URL (or the proxy's own loopback) works.
        for url in ('https://ha.example.com/api/waveshare-sensors', 'https://example.com/sensors/living-room.json',
                    'http://127.0.0.1:8080/api/template-proxy'):
            with self.subTest(url=url):
                _, resource = hs.load_home_client(self.write({**self.BASE, 'resource_url': url}))
                self.assertEqual(resource['resource_url'], url)

    def test_bearer_scope_defaults_to_authelia_and_is_configurable(self):
        from waveshare_bridge.authelia_client import BEARER_SCOPE
        no_scope = {k: v for k, v in self.BASE.items() if k != 'scope'}
        self.assertEqual(hs.load_home_client(self.write(no_scope))[0]['scope'], BEARER_SCOPE)
        self.assertEqual(hs.load_home_client(self.write({**self.BASE, 'scope': ''}))[0]['scope'], BEARER_SCOPE)
        for scope in ('ha.sensors.read', 'sensors:read api://waveshare/read', 'authelia.bearer.authz extra.scope'):
            with self.subTest(scope=scope):
                self.assertEqual(hs.load_home_client(self.write({**self.BASE, 'scope': scope}))[0]['scope'], scope)

    def test_bearer_scope_is_not_accepted_for_the_hermes_client(self):
        from waveshare_bridge.authelia_client import validate_client
        base = {k: v for k, v in self.BASE.items() if not k.startswith('resource')}
        with self.assertRaises(ValueError):
            validate_client(base)


class FakeHome:
    def __init__(self):
        self.calls = 0

        self.chosen = []

    async def frame(self, version=1):
        self.calls += 1
        if version == 2:
            return hs.encode_frame2(hs.ST_OK, READINGS, (tuple(HOUSE), 0))
        return hs.encode_frame(hs.ST_OK, READINGS)

    async def set_mode(self, name):
        self.chosen.append(name)
        if name not in HOUSE:
            return 422, None
        return 200, hs.encode_frame2(hs.ST_OK, READINGS, (tuple(HOUSE), HOUSE.index(name)))


class FakePhone:
    provider_names = frozenset({'hermes', 'home_assistant'})

    def __init__(self, home):
        self._home = home

    def allowed(self, board):
        return True

    def home_allowed(self, board):
        return self._home

    def status(self, board, provider='hermes', header=False):
        from waveshare_bridge import phone_pair
        return phone_pair.encode_status('none', flags=phone_pair.FLAG_REQUIRED)


class RouteTests(unittest.IsolatedAsyncioTestCase):
    async def client(self, phone):
        self.home = FakeHome()
        self.http = TestClient(TestServer(bridge.make_app(live_sample(), authorizer(TOKEN), home=self.home, phone=phone)))
        await self.http.start_server()
        return self.http

    async def asyncTearDown(self):
        await self.http.close()

    async def test_board_token_get_only_no_query(self):
        c = await self.client(FakePhone(True))
        self.assertEqual((await c.get('/v1/home')).status, 401)
        self.assertEqual((await c.get('/v1/home', headers={'Authorization': 'Bearer ' + 'd' * 64})).status, 401)
        self.assertEqual((await c.put('/v1/home', headers=AUTH)).status, 405)
        self.assertEqual((await c.get('/v1/home?entity=x', headers=AUTH)).status, 404)
        self.assertEqual(self.home.calls, 0)
        response = await c.get('/v1/home', headers=AUTH)
        self.assertEqual((response.status, response.content_type, response.headers['Cache-Control']),
                         (200, 'application/octet-stream', 'no-store'))
        self.assertEqual(hs.decode_frame(await response.read())[1]['temperature'][0], 23.4)

    async def test_board_without_a_home_sign_in_gets_nothing(self):
        c = await self.client(FakePhone(False))
        response = await c.get('/v1/home', headers=AUTH)
        self.assertEqual((response.status, await response.text()), (409, 'home_auth'))
        self.assertEqual(self.home.calls, 0)

    async def test_the_modes_only_for_a_board_that_asks(self):
        c = await self.client(FakePhone(True))
        for headers, size in (({}, 48), ({'X-Home-Frame': '2'}, hs.FRAME2_SIZE), ({'X-Home-Frame': '3'}, 48), ({'X-Home-Frame': ''}, 48)):
            self.assertEqual(len(await (await c.get('/v1/home', headers={**AUTH, **headers})).read()), size, headers)

    async def test_choosing_a_mode(self):
        c = await self.client(FakePhone(True))
        response = await c.post('/v1/home', headers={**AUTH, 'X-Home-Mode': 'Night'})
        self.assertEqual((response.status, response.content_type, response.headers['Cache-Control']), (200, 'application/octet-stream', 'no-store'))
        self.assertEqual(hs.decode_frame2(await response.read())[2], (tuple(HOUSE), 1))
        self.assertEqual((await c.post('/v1/home', headers={**AUTH, 'X-Home-Mode': 'Party'})).status, 422)
        self.assertEqual(self.home.chosen, ['Night', 'Party'])

    async def test_choosing_needs_the_board_the_sign_in_and_one_name(self):
        c = await self.client(FakePhone(True))
        night = {'X-Home-Mode': 'Night'}
        self.assertEqual((await c.post('/v1/home', headers=night)).status, 401)
        self.assertEqual((await c.post('/v1/home', headers={**night, 'Authorization': 'Bearer ' + 'd' * 64})).status, 401)
        self.assertEqual((await c.post('/v1/home', headers=AUTH)).status, 400)
        self.assertEqual((await c.post('/v1/home', headers={**AUTH, **night}, data=b'x')).status, 400)
        self.assertEqual((await c.post('/v1/home', headers=[*AUTH.items(), ('X-Home-Mode', 'Night'), ('X-Home-Mode', 'Away')])).status, 400)
        self.assertEqual((await c.post('/v1/home?mode=Night', headers=AUTH)).status, 404)
        self.assertEqual((await c.post('/v1/live', headers={**AUTH, **night})).status, 405)
        await self.http.close()
        for phone in (FakePhone(False), None):     # signed out, or the person is in none of the groups
            c = await self.client(phone)
            response = await c.post('/v1/home', headers={**AUTH, **night})
            self.assertEqual((response.status, await response.text(), self.home.chosen), (409, 'home_auth', []))
            await self.http.close()

    async def test_no_phone_sign_in_configured_means_no_home(self):
        c = await self.client(None)
        response = await c.get('/v1/home', headers=AUTH)
        self.assertEqual((response.status, await response.text()), (409, 'home_auth'))
        self.assertEqual(self.home.calls, 0)

    async def test_route_absent_without_a_source(self):
        self.http = TestClient(TestServer(bridge.make_app(live_sample(), authorizer(TOKEN))))
        await self.http.start_server()
        self.assertEqual((await self.http.get('/v1/home', headers=AUTH)).status, 404)

if __name__ == '__main__':
    unittest.main()
