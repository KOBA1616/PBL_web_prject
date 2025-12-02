from playwright.sync_api import sync_playwright
import os

def run(playwright):
    browser = playwright.chromium.launch(headless=True)
    page = browser.new_page()

    # Path to the generated local index.html
    # We use file:// protocol
    filepath = os.path.abspath('index.html')
    url = f'file://{filepath}'

    print(f"Navigating to {url}")
    page.goto(url)

    # Wait a bit for the WebSocket connection attempt to fail and update status
    # The default timeout for connection attempt is small in our local handling?
    # In web_client.h, we changed it to:
    # 1. Detect file://
    # 2. Try to connect to 192.168.42.1
    # 3. Connection will likely fail (timeout or immediate error depending on network)
    # The timeout for ws connect in JS isn't explicitly set, but it usually takes a few seconds or fails immediately.

    # We can wait for the statusDisplay to contain "未接続" or "オフライン"
    # Or "WebSocket接続エラー"

    # Let's wait for a few seconds to let the JS execute
    page.wait_for_timeout(3000)

    # Take screenshot
    screenshot_path = 'verification/offline_mode.png'
    page.screenshot(path=screenshot_path)
    print(f"Screenshot saved to {screenshot_path}")

    # Verify status text
    status_text = page.locator('#status_display').text_content()
    print(f"Status Display Text: {status_text}")

    # Check if connection overlay is hidden (it should be hidden in offline mode)
    overlay_hidden = page.locator('#connection-overlay').get_attribute('class')
    print(f"Overlay classes: {overlay_hidden}")

    browser.close()

with sync_playwright() as playwright:
    run(playwright)
