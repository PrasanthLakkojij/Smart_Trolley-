"""Local Smart Trolley dashboard, PDF generator, and receipt mail service."""

import argparse
import base64
from datetime import datetime
from email.message import EmailMessage
from getpass import getpass
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from io import BytesIO
import json
import os
from pathlib import Path
import re
import smtplib
import ssl

from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen import canvas

ROOT = Path(__file__).resolve().parent
DASHBOARD = ROOT / "smart-trolley-monitor.html"
RECIPIENT = "satishkedarisetti140@gmail.com"
CATALOG = {"Tea": 20, "Milk": 30}
PORT = 8000
ORIGINS = {f"http://{host}:{PORT}" for host in ("127.0.0.1", "localhost")}


def amount(value):
    return f"Rs {value:,}"


def product_images():
    source = DASHBOARD.read_text(encoding="utf-8")
    images = {}
    for name in CATALOG:
        pattern = rf"\['{re.escape(name)}', \{{[^\n]*?image: 'data:image/jpeg;base64,([^']+)'"
        match = re.search(pattern, source)
        if match:
            images[name] = ImageReader(BytesIO(base64.b64decode(match[1], validate=True)))
    return images


def validate_bill(data):
    if not isinstance(data, dict) or type(data.get("demo")) is not bool:
        raise ValueError("Invalid bill.")
    items = data.get("items")
    if not isinstance(items, list) or not 1 <= len(items) <= len(CATALOG):
        raise ValueError("Invalid item list.")

    rows = {}
    for item in items:
        if not isinstance(item, dict):
            raise ValueError("Invalid item.")
        name, qty = item.get("name"), item.get("qty")
        if not isinstance(name, str) or name not in CATALOG or name in rows:
            raise ValueError("Unknown or duplicate product.")
        if type(qty) is not int or not 1 <= qty <= 999:
            raise ValueError("Invalid quantity.")
        rows[name] = qty

    total = sum(CATALOG[name] * qty for name, qty in rows.items())
    if type(data.get("total")) is not int or total != data["total"]:
        raise ValueError("Bill total does not match the items.")
    return rows, total, data["demo"]


def make_pdf(rows, total, demo, images):
    output = BytesIO()
    page = canvas.Canvas(output, pagesize=A4)
    page.setTitle("Smart Trolley 101 Receipt")
    page.setAuthor("Smart Trolley")
    width, height = A4
    ink = colors.HexColor("#1B3835")
    mint = colors.HexColor("#E6F6EF")
    muted = colors.HexColor("#4D6360")
    page.setFillColor(ink)
    page.roundRect(40, height - 165, width - 80, 119, 18, fill=1, stroke=0)
    page.setFillColor(colors.white)
    page.setFont("Helvetica-Bold", 28)
    page.drawString(62, height - 92, "Smart Trolley")
    page.setFont("Helvetica", 12)
    page.drawString(62, height - 119, "Trolley 101  /  " + ("Demo receipt" if demo else "Purchase receipt"))
    page.drawString(62, height - 139, datetime.now().astimezone().strftime("%d %b %Y, %I:%M %p"))

    top = height - 206
    page.setFillColor(muted)
    page.setFont("Helvetica-Bold", 11)
    page.drawString(54, top, "PRODUCT")
    page.drawRightString(435, top, "QUANTITY")
    page.drawRightString(541, top, "AMOUNT")

    y = top - 79
    for name, qty in rows.items():
        page.setFillColor(mint)
        page.roundRect(40, y, width - 80, 62, 10, fill=1, stroke=0)
        if name in images:
            photo = images[name]
            iw, ih = photo.getSize()
            scale = min(62 / iw, 46 / ih)
            page.drawImage(photo, 54 + (62 - iw * scale) / 2,
                           y + 8 + (46 - ih * scale) / 2,
                           width=iw * scale, height=ih * scale)
        page.setFillColor(ink)
        page.setFont("Helvetica-Bold", 15)
        page.drawString(131, y + 36, name)
        page.drawRightString(435, y + 24, str(qty))
        page.drawRightString(541, y + 24, amount(qty * CATALOG[name]))
        page.setFillColor(muted)
        page.setFont("Helvetica", 11)
        page.drawString(131, y + 19, amount(CATALOG[name]) + " each")
        y -= 72

    page.setFillColor(ink)
    page.roundRect(40, y, width - 80, 53, 10, fill=1, stroke=0)
    page.setFillColor(colors.white)
    page.setFont("Helvetica-Bold", 17)
    page.drawString(54, y + 19, "Total bill")
    page.drawRightString(541, y + 19, amount(total))
    page.setFillColor(muted)
    page.setFont("Helvetica", 12)
    page.drawString(54, y - 35, "Thank you for shopping!")
    page.showPage()
    page.save()
    return output.getvalue()


def send_receipt(sender, password, rows, total, pdf):
    message = EmailMessage()
    message["From"] = sender
    message["To"] = RECIPIENT
    message["Subject"] = "Smart Trolley 101 receipt"
    lines = [f"{name}: {qty} × {amount(CATALOG[name])} = {amount(qty * CATALOG[name])}"
             for name, qty in rows.items()]
    message.set_content("Smart Trolley 101\n\n" + "\n".join(lines) +
                        f"\n\nTotal bill: {amount(total)}\n\nYour PDF receipt is attached.")
    message.add_attachment(pdf, maintype="application", subtype="pdf",
                           filename="trolley-101-bill.pdf")
    with smtplib.SMTP_SSL("smtp.gmail.com", 465, timeout=12,
                          context=ssl.create_default_context()) as smtp:
        smtp.login(sender, password)
        smtp.send_message(message)


class ReceiptHandler(BaseHTTPRequestHandler):
    def valid_host(self):
        return f"http://{self.headers.get('Host', '')}" in ORIGINS

    def do_GET(self):
        if not self.valid_host():
            self.send_error(403)
            return
        if self.path in ("/", "/smart-trolley-monitor.html"):
            self.reply(200, "text/html; charset=utf-8", DASHBOARD.read_bytes())
        else:
            self.send_error(404)

    def do_POST(self):
        if self.path != "/api/receipt":
            self.send_error(404)
            return
        origin = self.headers.get("Origin")
        if (not self.valid_host() or origin != f"http://{self.headers.get('Host', '')}"
                or self.headers.get_content_type() != "application/json"):
            self.send_error(403)
            return

        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 1 <= size <= 4096:
                raise ValueError("Invalid request size.")
            rows, total, demo = validate_bill(json.loads(self.rfile.read(size)))
        except (ValueError, UnicodeError):
            self.send_error(400, "Invalid receipt")
            return

        pdf = make_pdf(rows, total, demo, self.server.images)
        status = "demo" if demo else "unconfigured"
        if not demo and self.server.sender and self.server.password:
            try:
                send_receipt(self.server.sender, self.server.password, rows, total, pdf)
                status = "sent"
            except (OSError, smtplib.SMTPException) as error:
                self.log_error("SMTP delivery failed: %s", type(error).__name__)
                status = "failed"
        payload = json.dumps({"email": status, "pdf": base64.b64encode(pdf).decode("ascii")})
        self.reply(200, "application/json", payload.encode("utf-8"))

    def reply(self, status, content_type, data):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--enable-email", action="store_true", help="Prompt for a Gmail sender and app password")
    options = parser.parse_args()
    sender = os.getenv("TROLLEY_GMAIL", "")
    password = os.getenv("TROLLEY_APP_PASSWORD", "")
    if options.enable_email:
        sender = input("Sender Gmail address: ").strip()
        password = getpass("Gmail app password: ").replace(" ", "")
        if not re.fullmatch(r"[^\s@]+@gmail\.com", sender, re.I) or not password:
            parser.error("Enter a Gmail address and its app password.")

    with ThreadingHTTPServer(("127.0.0.1", PORT), ReceiptHandler) as server:
        server.sender = sender
        server.password = password
        server.images = product_images()
        print(f"Open http://localhost:{PORT} in Chrome or Edge.", flush=True)
        print("Automatic email is configured." if sender and password else
              "PDF mode. Start with --enable-email to send receipts.", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
