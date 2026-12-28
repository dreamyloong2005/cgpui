"""Locate the browser used for CSS cascade and assertion replay."""
import os
from pathlib import Path
import shutil


def browser_path():
    explicit = os.getenv("CGPUI_GRID_BROWSER")
    if explicit:
        return Path(explicit)
    for exe in ("chromium", "google-chrome", "chromium-browser", "chrome"):
        if path := shutil.which(exe):
            return Path(path)
    for path in ("C:/Program Files/Google/Chrome/Application/chrome.exe",
                 "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
                 "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"):
        if Path(path).is_file():
            return Path(path)
    return None
