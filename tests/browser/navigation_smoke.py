"""Browser smoke test against the actual WebGL bundle and a replayed public address result.

Run `python -m http.server 8765 --directory build/release` after bundle.py, then
`python tests/browser/navigation_smoke.py` (Playwright chromium required).
"""
from playwright.sync_api import sync_playwright
import os

BASE = os.environ.get("PERTH_TEST_URL", "http://127.0.0.1:8765/perth-demo.html")
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, args=[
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
    page.goto(BASE, wait_until="domcontentloaded")
    page.wait_for_function("!document.querySelector('#drive').disabled", timeout=120000)
    page.locator("#drive").click(timeout=120000)
    page.wait_for_function("!document.querySelector('#navigation').hidden", timeout=120000)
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
    browser.close()
    print("WebGL viewer, address selection, route, map, controls and return to orbit passed.")
