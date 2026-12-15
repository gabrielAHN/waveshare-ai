"""The request-path context survives a reload / second copy of ``core.py``.

The dashboard installs ``PathContextMiddleware`` once at startup. A later re-registration (or a
profile-scoped plugin copy) loads ``core.py`` again under the same ``sys.modules`` name; its
provider must still see the path that first middleware records, or every valid token is refused.
"""
from __future__ import annotations

import importlib.util
import shutil
import sys
from pathlib import Path

import pytest

PLUGIN_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).parent))
from test_provider import SETTINGS, IdP, core  # noqa: E402

USAGE = "/api/plugins/waveshare-sessions/usage"


@pytest.fixture
def reload_core(tmp_path):
    """What the plugin loader does for a copy at another path: replace the module entry."""
    original = sys.modules.get("waveshare_sessions_core")
    shutil.copy(PLUGIN_DIR / "core.py", tmp_path / "core.py")

    def _reload():
        spec = importlib.util.spec_from_file_location("waveshare_sessions_core", tmp_path / "core.py")
        module = importlib.util.module_from_spec(spec)
        sys.modules["waveshare_sessions_core"] = module
        spec.loader.exec_module(module)
        return module

    yield _reload
    if original is not None:
        sys.modules["waveshare_sessions_core"] = original


@pytest.fixture
def client_for():
    from fastapi import FastAPI
    from fastapi.testclient import TestClient

    def _make(providers, idp, install=None):
        app = FastAPI()
        if install is not None:
            assert install.install_path_context(app)

        @app.get(USAGE)
        async def usage():
            return {"recognised": providers["current"].verify_token(token=idp.token()) is not None}

        return TestClient(app)
    return _make


def test_reloaded_module_shares_the_installed_middleware_context(reload_core, client_for):
    idp = IdP()
    providers = {"current": core.build_provider(SETTINGS, transport=idp.transport())}
    client = client_for(providers, idp, install=core)
    assert client.get(USAGE).json() == {"recognised": True}

    fresh = reload_core()
    assert fresh is not core
    providers["current"] = fresh.build_provider(SETTINGS, transport=idp.transport())
    assert client.get(USAGE).json() == {"recognised": True}, "provider from a reloaded core.py lost the request path"
    assert fresh.CURRENT_PATH is core.CURRENT_PATH


def test_still_fails_closed_without_installed_middleware(reload_core, client_for):
    idp = IdP()
    fresh = reload_core()
    providers = {"current": fresh.build_provider(SETTINGS, transport=idp.transport())}
    client = client_for(providers, idp)
    assert client.get(USAGE).json() == {"recognised": False}
    assert fresh.CURRENT_PATH.get() is None


@pytest.mark.parametrize("path", ["/api/gateway/drain", USAGE + "/extra", "/api/ws"])
def test_reloaded_provider_keeps_exact_path_pinning(reload_core, path):
    idp = IdP()
    fresh = reload_core()
    provider = fresh.build_provider(SETTINGS, transport=idp.transport())
    marker = fresh.CURRENT_PATH.set(path)
    try:
        assert provider.verify_token(token=idp.token()) is None
    finally:
        fresh.CURRENT_PATH.reset(marker)
