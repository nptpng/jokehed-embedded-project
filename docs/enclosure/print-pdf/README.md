# Print PDF source (DayDial-3D-Print)

`guide.html` (Thai, 2 pages, print-only) + `img/` (cropped part thumbnails) → `DayDial-3D-Print/DayDial-ไฟล์ที่ต้องพิมพ์.pdf`.

Rebuild after a size change:
1. `cd docs/enclosure && python daydial_box.py` (new STL) and copy `stl/1_*.stl … 9_*.stl` to `DayDial-3D-Print/stl/` (no test piece).
2. Pictures: `python print-pdf/scripts/render_parts.py` (edit its OUT path to `print-pdf/raw/`), then crop white borders with PIL into `print-pdf/img/`.
3. Edit sizes / times in `guide.html`.
4. PDF with headless Edge (pymupdf is blocked by Windows policy):
   `"C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" --headless=new --disable-gpu --no-pdf-header-footer --print-to-pdf="<out.pdf>" "file:///<abs path>/guide.html"`
