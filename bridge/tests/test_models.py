"""WBM1 model lists for each bot's page in Settings: configuration, wire frame, the real HTTP route and its gates."""
import copy
import struct
import unittest
import zlib

from aiohttp.test_utils import TestClient, TestServer

from waveshare_bridge import bots, config
from waveshare_bridge import live_bridge as bridge
from tests.support import TOKEN, live_sample, authorizer

AUTH = {'Authorization': 'Bearer ' + TOKEN}
LISTED = {
    'helper': [{'name': 'Fast', 'arg': 'vendor/small-model'},
               {'name': 'Deep', 'arg': 'big-model --provider acme'}],
    'coding': [{'name': 'Code', 'arg': 'code-model-1'}],
}


def phone_for(groups):
    from waveshare_bridge import phone_pair
    auth = authorizer()
    board = auth.registry.match(bytes.fromhex(TOKEN))
    if groups is not None:
        auth.registry.set_phone(board['id'], 'sam', 'Sam', groups=groups)
    phone = phone_pair.PhonePairing.from_specs(auth.registry, None, [
        {'provider': 'hermes', 'issuer_base': 'https://auth.example.com', 'groups': ['admins']}])
    return auth, phone


class ArgumentTests(unittest.TestCase):
    def test_plain_model_arguments_pass(self):
        for arg in ('model-a', 'vendor/model:1.5', 'model-b --provider acme', 'a@b+c=d'):
            self.assertTrue(bots.valid_model_arg(arg), arg)

    def test_flags_that_change_defaults_or_reset_are_refused(self):
        for arg in ('', 'x --global', 'x --session', 'x --once', '--provider p', 'reset', 'RESET', 'x  y',
                    ' x', 'x ', 'a b c d e', 'x;y', 'x"y', 'x\\y', 'x\ny', '-x', 'x --provider p --global',
                    'x --provider', 'x --provider --provider', 'x --provider --provider p', 'x --provider p --provider',
                    'x' * 48, 'mödel', 'x --Provider p', 'x $(y)', 'x\u202ey'):
            self.assertFalse(bots.valid_model_arg(arg), repr(arg))

    def test_names_are_short_printable_ascii(self):
        self.assertTrue(bots.valid_model_name('Fast 2'))
        for name in ('', 'x' * 16, 'Gr\u00fcn', 'a\tb', None, 5):
            self.assertFalse(bots.valid_model_name(name), repr(name))


class ConfigTests(unittest.TestCase):
    def hermes(self, **extra):
        return config._hermes({'bots': ['helper', 'atlas', 'coding'], **extra})

    def test_default_is_an_empty_list(self):
        self.assertEqual(self.hermes()['bot_models'], {})
        self.assertEqual(config._flat({}, None)['bot_models'], {})

    def test_accepts_a_short_list_per_configured_bot(self):
        self.assertEqual(self.hermes(bot_models=LISTED)['bot_models'], LISTED)

    def test_rejects_bad_configuration(self):
        bad = [
            {'nobody': LISTED['helper']},
            {'helper': [{'name': 'X', 'arg': 'm --global'}]},
            {'helper': [{'name': 'X', 'arg': 'm', 'extra': 1}]},
            {'helper': [{'name': 'x' * 16, 'arg': 'm'}]},
            {'helper': [{'name': 'a%d' % i, 'arg': 'm%d' % i} for i in range(6)]},
            {'helper': [{'name': 'A', 'arg': 'm'}, {'name': 'B', 'arg': 'm'}]},
            {'helper': 'm'}, ['helper'],
        ]
        for value in bad:
            with self.assertRaises(ValueError, msg=repr(value)):
                self.hermes(bot_models=value)

    def test_example_config_documents_the_key(self):
        import json
        import pathlib
        path = pathlib.Path(__file__).resolve().parents[1] / 'examples' / 'bridge.example.json'
        data = json.loads(path.read_text())
        listed = data['providers']['hermes']['bot_models']
        self.assertEqual(self.hermes(bot_models=listed)['bot_models'], listed)


class FrameTests(unittest.TestCase):
    def test_size_and_round_trip(self):
        self.assertEqual(bots.MODELS_FRAME_SIZE, 1020)
        frame = bots.encode_models_frame(('helper', 'atlas', 'coding'), LISTED)
        self.assertEqual(len(frame), 1020)
        self.assertEqual(frame[:8], b'WBM1\x01\x02\x00\x00')
        self.assertEqual(bots.decode_models_frame(frame), LISTED)

    def test_default_frame_has_no_bots(self):
        frame = bots.ModelList(None, ('helper', 'atlas')).frame()
        self.assertEqual(bots.decode_models_frame(frame), {})
        self.assertEqual(frame[4:8], b'\x01\x00\x00\x00')

    def test_wbt1_layout_is_unchanged(self):
        self.assertEqual((bots.MAGIC, bots.FRAME_SIZE, bots.BOT_FMT), (b'WBT1', 8 + 3 * 44 + 4, '<12s12s12sBBBBI'))

    def test_decoder_is_strict(self):
        frame = bytearray(bots.encode_models_frame(('helper', 'coding'), LISTED))

        def seal(data):
            data[-4:] = struct.pack('<I', zlib.crc32(bytes(data[:-4])))
            return bytes(data)

        def mutate(offset, value):
            data = bytearray(frame)
            data[offset] = value
            return seal(data)
        for bad in (bytes(frame[:-1]), bytes(frame) + b'\0', bytes(frame[:-1]) + b'\x00',
                    mutate(0, ord('X')), mutate(4, 2), mutate(5, 4), mutate(6, 1),
                    mutate(8 + 12, 6),                      # count above the per-bot maximum
                    mutate(8 + 16 + 1, 0),                  # a NUL inside the first name, text after it
                    mutate(8 + 16 + 20, ord('?')),          # a character the argument may not contain
                    mutate(8 + 336 * 2, ord('z'))):         # junk in an unused bot slot
            with self.assertRaises(ValueError):
                bots.decode_models_frame(bad)

    def test_frame_never_carries_a_global_flag(self):
        self.assertNotIn(b'global', bots.encode_models_frame(('helper', 'coding'), LISTED))


class RouteTests(unittest.IsolatedAsyncioTestCase):
    async def client_for(self, models, groups=('admins',), plugins=None):
        auth, phone = phone_for(list(groups) if groups is not None else None)
        app = bridge.make_app(live_sample(), auth, phone=phone, models=models, plugins=plugins)
        client = TestClient(TestServer(app))
        await client.start_server()
        self.addAsyncCleanup(client.close)
        return client

    async def test_serves_the_configured_lists_to_a_signed_in_board(self):
        client = await self.client_for(bots.ModelList(LISTED))
        response = await client.get('/v1/models', headers=AUTH)
        self.assertEqual(response.status, 200)
        self.assertEqual(response.content_type, 'application/octet-stream')
        self.assertEqual(response.headers['Cache-Control'], 'no-store')
        self.assertEqual(bots.decode_models_frame(await response.read()), LISTED)

    async def test_unconfigured_bridge_answers_an_empty_list(self):
        client = await self.client_for(bots.ModelList())
        response = await client.get('/v1/models', headers=AUTH)
        self.assertEqual(response.status, 200)
        self.assertEqual(bots.decode_models_frame(await response.read()), {})

    async def test_phone_gate_hides_the_lists(self):
        for groups in (None, ['strangers']):
            client = await self.client_for(bots.ModelList(LISTED), groups=groups)
            response = await client.get('/v1/models', headers=AUTH)
            self.assertEqual(response.status, 200)
            self.assertEqual(bots.decode_models_frame(await response.read()), {}, groups)

    async def test_authentication_method_and_query_rules_match_bots(self):
        client = await self.client_for(bots.ModelList(LISTED))
        self.assertEqual((await client.get('/v1/models')).status, 401)
        self.assertEqual((await client.get('/v1/models', headers={'Authorization': 'Bearer ' + 'd' * 64})).status, 401)
        self.assertEqual((await client.post('/v1/models', headers=AUTH)).status, 405)
        self.assertEqual((await client.get('/v1/models?x=1', headers=AUTH)).status, 404)
        self.assertEqual((await client.get('/v1/models', headers={**AUTH, 'Content-Length': '2'}, data=b'{}')).status, 400)

    async def test_a_bridge_without_the_route_answers_404(self):
        client = await self.client_for(None)
        self.assertEqual((await client.get('/v1/models', headers=AUTH)).status, 404)
        self.assertEqual((await client.get('/v1/models')).status, 404)

    async def test_route_follows_the_ai_tile(self):
        client = await self.client_for(bots.ModelList(LISTED), plugins=['sparkles'])
        self.assertEqual((await client.get('/v1/models', headers=AUTH)).status, 404)


if __name__ == '__main__':
    unittest.main()
