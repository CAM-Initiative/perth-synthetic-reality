"""Browser smoke test against the actual WebGL bundle and a replayed public address result.

Run `python -m http.server 8765 --directory build/release` after bundle.py, then
`python tests/browser/navigation_smoke.py` (Playwright chromium required).
"""
from playwright.sync_api import sync_playwright
import os

BASE = os.environ.get("PERTH_TEST_URL", "http://127.0.0.1:8765/perth-demo.html")
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, executable_path=os.environ.get("PERTH_CHROMIUM"), args=[
        "--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader",
        "--disable-dev-shm-usage", "--no-sandbox",
    ])
    page = browser.new_page(viewport={"width": 1280, "height": 800})
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    # Verified real public address result, raster and route code run unmocked.
    page.route("https://openlandfabric.org/geocode?**", lambda route: route.fulfill(
        json={"results": [{"state": "WA", "lat": -31.95813698, "lon": 115.86681137,
                           "address": "200 ADELAIDE TERRACE PERTH WA 6000"}]},
        headers={"Access-Control-Allow-Origin": "*"},
    ))
    # Replay a privacy-processed KartaView response; the real endpoint and
    # JPEG were separately checked against public Perth coordinates.
    photo_requests = []
    def photos(route):
        from urllib.parse import urlparse, parse_qs
        query = parse_qs(urlparse(route.request.url).query)
        photo_requests.append(query)
        lat, lng = query["lat"][0], query["lng"][0]
        row = {"id":"1", "lat":lat, "lng":lng, "visibility":"public", "status":"active",
               "autoImgProcessingStatus":"FINISHED", "autoImgProcessingResult":"BLURRED",
               "imageProcUrl":"https://cdn.kartaview.org/pr:sharp/test",
               "shotDate":"2019-08-20 01:41:14.000", "heading":"90"}
        route.fulfill(json={"result":{"data":[row]}}, headers={"Access-Control-Allow-Origin":"*"})
    page.route("https://api.kartaview.org/2.0/photo/?**", photos)
    # Synthetic test pixel; don't redistribute any actual KartaView imagery.
    page.route("https://cdn.kartaview.org/pr:sharp/test", lambda route: route.fulfill(
        content_type="image/svg+xml", body='<svg xmlns="http://www.w3.org/2000/svg" width="2" height="2"><rect width="2" height="2" fill="blue"/></svg>',
    ))
    page.goto(BASE, wait_until="domcontentloaded")
    page.wait_for_function("!document.querySelector('#drive').disabled", timeout=120000)
    page.locator("#drive").click(timeout=120000)
    page.wait_for_function("!document.querySelector('#navigation').hidden", timeout=120000)
    assert page.evaluate("window.__drive.signs()") > 100
    assert page.locator("#nav-sign").count() == 0
    assert not photo_requests
    page.locator("#nav-signs").click()
    assert page.locator("#nav-signs").get_attribute("aria-pressed") == "false"
    page.locator("#nav-signs").click()
    page.locator("#nav-photo").click()
    page.wait_for_function("document.querySelector('#photo-image').naturalWidth > 0", timeout=30000)
    assert "2019-08-20" in page.locator("#photo-description").inner_text()
    assert "Grab and KartaView Contributors" in page.locator("#photo-credit").inner_text()
    assert len(photo_requests) == 1
    page.locator("#photo-close").click()
    assert page.locator("#photo-panel").is_hidden()
    page.locator("#nav-query").fill("200 Adelaide Terrace Perth WA")
    page.locator("#nav-submit").click()
    page.locator("#nav-results button").first.click(timeout=120000)
    page.wait_for_function("!document.querySelector('#nav-reroute').disabled")
    assert "No playable route" not in page.locator("#nav-turn").inner_text()
    assert "ADELAIDE" in page.locator("#nav-status").inner_text()
    page.locator("#nav-north").click()
    assert page.locator("#nav-north").get_attribute("aria-pressed") == "false"
    page.keyboard.press("m")
    page.wait_for_function("!document.querySelector('#bigmap').hidden")
    page.keyboard.press("m")
    page.wait_for_function("document.querySelector('#bigmap').hidden")
    page.locator("#nav-clear").click()
    assert "Choose a destination" in page.locator("#nav-turn").inner_text()
    page.locator("#nav-pick").click()
    page.wait_for_function("!document.querySelector('#bigmap').hidden")
    page.keyboard.press("Escape")
    page.wait_for_function("document.querySelector('#bigmap').hidden")
    page.locator("#drive").click()
    assert page.locator("#navigation").is_hidden()
    assert not errors, errors
    print("WebGL viewer, fixed 3D signs, street photograph panel, address selection, route, map, controls and return to orbit passed.")
    page.close()
    # Launch the dedicated photo-texture pilot, not the ordinary viewer.
    pilot = browser.new_page(viewport={"width": 1280, "height": 800})
    pilot_errors = []
    pilot.on("pageerror", lambda e: pilot_errors.append(str(e)))
    pilot.goto(BASE+"?pilot=esplanade", wait_until="domcontentloaded")
    pilot.wait_for_function("!document.querySelector('#pilot-panel').hidden", timeout=120000)
    assert pilot.evaluate("window.__drive.pilot()") == 2
    car = pilot.evaluate("window.__drive.car()")
    assert 165 < car["x"] < 190 and -440 < car["z"] < -405, car
    pixels = pilot.evaluate("window.__drive.comparePilot()")
    print("Pilot actual WebGL pixel comparison:", pixels)
    assert pixels["glError"] == 0, pixels
    assert pixels["facades"] == 2 and pixels["changed"] > 500, pixels
    os.makedirs("build/pilot-evidence", exist_ok=True)
    pilot.screenshot(path="build/pilot-evidence/textures-on.png")
    pilot.locator("#pilot-textures").click()
    assert pilot.locator("#pilot-textures").get_attribute("aria-pressed") == "false"
    pilot.screenshot(path="build/pilot-evidence/textures-off.png")
    pilot.locator("#pilot-textures").click()
    pilot.locator("#pilot-camera").click()
    assert pilot.locator("#pilot-camera").inner_text() == "Chase view"
    pilot.locator("#pilot-camera").click()
    pilot.locator("#pilot-reset").click()
    assert 165 < pilot.evaluate("window.__drive.car().x") < 190
    assert not pilot_errors, pilot_errors
    browser.close()
    print("Photo-texture pilot, automatic Esplanade spawn, visible framebuffer change and control toggles passed.")
