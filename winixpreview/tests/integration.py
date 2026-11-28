"""Exercise the real launcher, resource scope, worker and protocol end to end."""
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile
import wave

from spreadsheet_fixture import write_workbook

INSPECT = sys.argv.pop(1)


class IntegrationTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory(prefix="winixpreview-test-")
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.environment = {**os.environ, "XDG_CONFIG_HOME": str(self.root / "config")}

    def inspect(self, path, *arguments):
        result = subprocess.run([INSPECT, *arguments, str(path)], capture_output=True, text=True, timeout=20, env=self.environment)
        self.assertEqual(result.returncode, 0, result.stderr)
        return json.loads(result.stdout)

    def test_web_and_code_extensions_and_unknown_text(self):
        for extension in ("html", "css", "js", "jsx", "ts", "tsx", "vue", "py", "rs", "json", "yaml", "brandnew"):
            with self.subTest(extension=extension):
                path = self.root / ("sample." + extension)
                path.write_text("مرحبا بالعالم\nconst example = 42;\n")
                result = self.inspect(path)
                self.assertEqual(result["backend"], "text")
                self.assertIn("مرحبا بالعالم", result["text"])

    def test_system_bubblewrap_is_not_used(self):
        tools = self.root / 'tools'
        tools.mkdir()
        marker = self.root / 'system-bwrap-was-used'
        trap = tools / 'bwrap'
        trap.write_text('#!/bin/sh\n: > "' + str(marker) + '"\nexit 97\n')
        trap.chmod(0o755)
        self.environment['PATH'] = str(tools) + os.pathsep + os.environ.get('PATH', '/usr/bin:/bin')
        path = self.root / 'sample.txt'
        path.write_text('private sandbox helper')
        self.assertEqual(self.inspect(path)['backend'], 'text')
        self.assertFalse(marker.exists(), 'Preview invoked the system/PATH bubblewrap')

    def test_missing_private_sandbox_fails_closed(self):
        tools = self.root / 'incomplete'
        tools.mkdir()
        inspect = tools / 'winixpreview-inspect'
        shutil.copyfile(INSPECT, inspect)
        inspect.chmod(0o755)
        # This deliberately relocated executable still needs its core library
        # before it can test the missing-sandbox error. Preserve that dependency
        # without changing the library path of normal installed-runtime tests.
        dependencies = subprocess.check_output(['ldd', INSPECT], text=True)
        for line in dependencies.splitlines():
            fields = line.split()
            if len(fields) >= 3 and fields[0] == 'libwinixpreview-core.so.0' and fields[1] == '=>':
                shutil.copyfile(fields[2], tools / fields[0])
                break
        worker = tools / 'winixpreview-worker'
        worker.write_text('#!/bin/sh\nexit 98\n')
        worker.chmod(0o755)
        path = self.root / 'sample.txt'
        path.write_text('must not reach an unsandboxed worker')
        result = subprocess.run([str(inspect), str(path)], capture_output=True, text=True,
                                timeout=20, env=self.environment)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn('Install the complete Winix Preview runtime', result.stderr)

    def test_large_text_last_block(self):
        path = self.root / "long.log"
        path.write_bytes(b"line\n" * 70000 + b"LAST-LINE")
        metadata = self.inspect(path)
        result = self.inspect(path, "--chunk", str(metadata["chunks"] - 1))
        self.assertTrue(result["text"].endswith("LAST-LINE"))

    def test_configurable_preview_size_limit(self):
        limit = 8 * 1024**3
        path = self.root / "sparse.log"
        marker = b"LAST-LINE"
        with path.open("wb") as file:
            file.write(b"line\n" * 16384)
            file.seek(limit - len(marker))
            file.write(marker)

        def assert_rejected(label):
            result = subprocess.run([INSPECT, str(path)], capture_output=True, text=True, timeout=20, env=self.environment)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(f"File exceeds the {label} input limit.", result.stderr)

        assert_rejected("1 GiB")
        config = Path(self.environment["XDG_CONFIG_HOME"]) / "Winix" / "Preview.ini"
        config.parent.mkdir(parents=True, exist_ok=True)
        config.write_text(f"[preview]\nsizeLimitBytes={limit}\n")
        result = self.inspect(path, "--chunk", str(limit // (128 * 1024) - 1))
        self.assertEqual(result["fileSize"], limit)
        self.assertTrue(result["text"].endswith(marker.decode()))
        with path.open("ab") as file:
            file.write(b"x")
        assert_rejected("8 GiB")

    def test_utf16(self):
        path = self.root / "unicode.txt"
        path.write_bytes("العربية 😃 UTF16".encode("utf-16"))
        self.assertIn("العربية 😃", self.inspect(path)["text"])

    def test_utf8_boundary_preserves_multibyte_characters(self):
        path = self.root / "boundary.txt"
        content = "x" * (128 * 1024 - 1) + "😃العربية" + "y" * (128 * 1024)
        path.write_text(content)
        chunks = [self.inspect(path, "--chunk", str(index))["text"] for index in range(3)]
        self.assertEqual("".join(chunks), content)

    def test_pdf_last_page(self):
        objects = [b"<< /Type /Catalog /Pages 2 0 R >>",
                   b"<< /Type /Pages /Kids [3 0 R 5 0 R 7 0 R] /Count 3 >>"]
        for page in range(3):
            content = (f"0.{page+2} 0.3 0.7 rg 20 20 200 250 re f").encode()
            objects.append(f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] /Contents {4+page*2} 0 R >>".encode())
            objects.append(b"<< /Length " + str(len(content)).encode() + b" >>\nstream\n" + content + b"\nendstream")
        document = bytearray(b"%PDF-1.4\n")
        offsets = [0]
        for index, obj in enumerate(objects, 1):
            offsets.append(len(document))
            document += str(index).encode() + b" 0 obj\n" + obj + b"\nendobj\n"
        xref = len(document)
        document += f"xref\n0 {len(objects)+1}\n0000000000 65535 f \n".encode()
        for offset in offsets[1:]:
            document += f"{offset:010d} 00000 n \n".encode()
        document += f"trailer\n<< /Size {len(objects)+1} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF".encode()
        path = self.root / "three-pages.pdf"
        path.write_bytes(document)
        result = self.inspect(path, "--page", "2")
        self.assertEqual(result["pageCount"], 3)
        self.assertEqual(result["render"]["page"], 2)
        detail = self.inspect(path, "--page", "2", "--width", "8192")["render"]
        self.assertGreater(detail["width"], 1600)
        self.assertLessEqual(detail["width"] * detail["height"] * 4, 16 * 1024 * 1024)

    def test_font_specimen(self):
        path = Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
        if not path.exists():
            self.skipTest("DejaVu Sans test font is unavailable")
        self.assertEqual(self.inspect(path, "--page", "0")["backend"], "font")

        oversized = self.root / "oversized.ttf"
        shutil.copyfile(path, oversized)
        with oversized.open("r+b") as font:
            font.truncate(32 * 1024**2 + 1)
        result = subprocess.run([INSPECT, str(oversized)], capture_output=True, text=True,
                                timeout=20, env=self.environment)
        self.assertEqual(result.returncode, 1)
        self.assertIn("Font exceeds its 32 MiB limit.", result.stderr)

    def test_zip_with_misleading_extension(self):
        for extension in ("docx", "pptx", "xlsx"):
            renamed = self.root / ("archive." + extension)
            with zipfile.ZipFile(renamed, "w") as archive:
                archive.writestr("readme.txt", "A ZIP with an Office-looking name.")
            self.assertEqual(self.inspect(renamed)["backend"], "archive")

    def test_spreadsheet_default_main_content_type(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not any(backend["id"] == "calamine" for backend in capabilities["backends"]):
            self.skipTest("The optional spreadsheet reader is disabled")

        fixture = self.root / "worksheets.xlsx"
        write_workbook(fixture)
        with zipfile.ZipFile(fixture) as package:
            parts = {name: package.read(name) for name in package.namelist()}
        types = "[Content_Types].xml"
        relationships = "_rels/.rels"
        workbook = "xl/workbook.xml"
        parts[types] = parts[types].replace(b'Override PartName="/xl/workbook.xml"', b'Default Extension="xml"')
        parts[relationships] = parts[relationships].replace(b'Target="xl/workbook.xml"', b'Target="/xl/workbook.xml"')

        def write_variant(name, entries):
            path = self.root / (name + ".xlsx")
            with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as package:
                for entry, data in entries.items():
                    package.writestr(entry, data)
            return path

        path = write_variant("default", parts)
        for sheet, expected in enumerate(("فاتورة ABC-123", "Second sheet")):
            result = self.inspect(path, "--sheet", str(sheet))
            self.assertEqual(result["backend"], "calamine")
            self.assertEqual(result["sheets"], ["الحسابات", "Summary"])
            self.assertEqual(result["range"]["cells"][0][:3], [0, 0, expected])

        overridden = dict(parts)
        overridden[types] = parts[types].replace(
            b'</Types>', b'<Override PartName="/xl/workbook.xml" ContentType="application/xml"/></Types>')
        unrelated = dict(overridden)
        unrelated[types] = overridden[types].replace(
            b'Default Extension="xml"', b'Override PartName="/xl/other.xml"')
        external = dict(parts)
        external[relationships] = parts[relationships].replace(
            b'Target="/xl/workbook.xml"', b'TargetMode="External" Target="/xl/workbook.xml"')
        missing = dict(parts)
        del missing[workbook]
        for name, entries in (("overridden", overridden), ("unrelated", unrelated),
                              ("external", external), ("missing", missing)):
            with self.subTest(name=name):
                self.assertEqual(self.inspect(write_variant(name, entries))["backend"], "archive")

    def test_spreadsheet_ranges_and_worksheet_direction(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not any(backend["id"] == "calamine" for backend in capabilities["backends"]):
            self.skipTest("The optional spreadsheet reader is disabled")

        path = self.root / "worksheets.xlsx"
        write_workbook(path)
        first = self.inspect(path)
        self.assertEqual(first["backend"], "calamine")
        self.assertEqual(first["sheets"], ["الحسابات", "Summary"])
        self.assertTrue(first["range"]["rightToLeft"])
        self.assertEqual(first["range"]["rows"], 101)
        self.assertEqual(first["range"]["columns"], 20)
        cells = {tuple(cell[:2]): cell[2:] for cell in first["range"]["cells"]}
        self.assertEqual(cells[(0, 0)][0], "فاتورة ABC-123")
        self.assertEqual(cells[(0, 1)][0], "12.50%")
        self.assertTrue(cells[(0, 1)][1] & 1)
        self.assertEqual(cells[(0, 1)][3], 0xFFFFDE80)
        self.assertEqual(cells[(0, 2)][0], "42")
        self.assertRegex(cells[(0, 3)][0], r"^2026-05-\d\d$")

        later = self.inspect(path, "--row", "69", "--column", "19")["range"]
        self.assertEqual((later["row"], later["column"]), (64, 16))
        self.assertEqual(later["cells"][0][:3], [5, 3, "far column"])
        second = self.inspect(path, "--sheet", "1")["range"]
        self.assertFalse(second["rightToLeft"])
        self.assertEqual(second["rows"], 80)
        self.assertEqual(second["cells"][0][:3], [0, 0, "Second sheet"])
        last = self.inspect(path, "--sheet", "1", "--row", "79")["range"]
        self.assertEqual(last["cells"][0][:3], [15, 0, "80"])

    def test_powerpoint_renders_requested_slide(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not any(backend["id"] == "powerpoint" for backend in capabilities["backends"]):
            self.skipTest("The optional PowerPoint renderer is disabled")

        path = self.root / "five-slides.pptx"
        presentation = "http://schemas.openxmlformats.org/presentationml/2006/main"
        drawing = "http://schemas.openxmlformats.org/drawingml/2006/main"
        relationship = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
        relationships = "http://schemas.openxmlformats.org/package/2006/relationships"
        slide_ids = "".join(f'<p:sldId id="{255 + n}" r:id="rId{n}"/>' for n in range(1, 6))
        slide_rels = "".join(f'<Relationship Id="rId{n}" Type="{relationship}/slide" Target="slides/slide{n}.xml"/>'
                             for n in range(1, 6))
        types = ('<Override PartName="/ppt/presentation.xml" '
                 'ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>')
        types += "".join(f'<Override PartName="/ppt/slides/slide{n}.xml" '
                         'ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
                         for n in range(1, 6))
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("[Content_Types].xml",
                             '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                             f'{types}</Types>')
            archive.writestr("_rels/.rels",
                             f'<Relationships xmlns="{relationships}"><Relationship Id="rId1" '
                             f'Type="{relationship}/officeDocument" Target="ppt/presentation.xml"/></Relationships>')
            archive.writestr("ppt/presentation.xml",
                             f'<p:presentation xmlns:p="{presentation}" xmlns:r="{relationship}">'
                             f'<p:sldIdLst>{slide_ids}</p:sldIdLst><p:sldSz cx="9144000" cy="5143500"/></p:presentation>')
            archive.writestr("ppt/_rels/presentation.xml.rels",
                             f'<Relationships xmlns="{relationships}">{slide_rels}</Relationships>')
            for n, color in enumerate(("C00000", "00A000", "0000C0", "B06000", "606060"), 1):
                archive.writestr(f"ppt/slides/slide{n}.xml",
                                 f'<p:sld xmlns:p="{presentation}" xmlns:a="{drawing}"><p:cSld><p:bg><p:bgPr>'
                                 f'<a:solidFill><a:srgbClr val="{color}"/></a:solidFill></p:bgPr></p:bg>'
                                 '<p:spTree/></p:cSld></p:sld>')
        images = []
        for page in (0, 4):
            output = self.root / f"slide-{page}.png"
            result = self.inspect(path, "--page", str(page), "--width", "960", "--output", str(output))
            self.assertEqual(result["backend"], "powerpoint")
            self.assertEqual(result["pageCount"], 5)
            self.assertEqual(result["render"]["page"], page)
            self.assertEqual((result["render"]["width"], result["render"]["height"]), (960, 540))
            images.append(output.read_bytes())
        self.assertNotEqual(*images)

    def test_word_document_pages(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not any(backend["id"] == "docboss" for backend in capabilities["backends"]):
            self.skipTest("The optional Word renderer is disabled")

        path = self.root / "two-pages.docx"
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("[Content_Types].xml",
                             '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                             '<Override PartName="/word/document.xml" '
                             'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
                             '</Types>')
            archive.writestr("_rels/.rels",
                             '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                             '<Relationship Id="rId1" Target="word/document.xml" '
                             'Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"/>'
                             '</Relationships>')
            archive.writestr("word/document.xml",
                             '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
                             '<w:body><w:p><w:pPr><w:bidi/></w:pPr><w:r><w:t>الصفحة الأولى</w:t></w:r></w:p>'
                             '<w:p><w:pPr><w:pageBreakBefore/></w:pPr><w:r><w:t>Second page</w:t></w:r></w:p>'
                             '<w:sectPr><w:pgSz w:w="12240" w:h="15840"/></w:sectPr></w:body></w:document>')
        pages = []
        for page in range(2):
            output = self.root / f"word-{page}.png"
            result = self.inspect(path, "--page", str(page), "--output", str(output), "--width", "612")
            self.assertEqual(result["backend"], "docboss")
            self.assertEqual(result["pageCount"], 2)
            self.assertEqual(result["render"]["page"], page)
            self.assertEqual((result["render"]["width"], result["render"]["height"]), (612, 792))
            pages.append(output.read_bytes())
        self.assertNotEqual(*pages)

        large = self.inspect(path, "--page", "0", "--width", "8192")["render"]
        self.assertLessEqual(large["width"] * large["height"] * 4, 16 * 1024 * 1024)
        invalid = subprocess.run([INSPECT, "--page", "2", str(path)], capture_output=True, text=True,
                                 timeout=20, env=self.environment)
        self.assertEqual(invalid.returncode, 1)
        self.assertIn("Invalid Word page", invalid.stderr)

    def test_additional_image_decoder(self):
        convert = shutil.which("magick") or shutil.which("convert")
        if not convert:
            self.skipTest("ImageMagick fixture generator is unavailable")
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not capabilities.get("additionalImageFormats"):
            self.skipTest("Optional ImageMagick backend is disabled")
        path = self.root / "old-format.miff"
        subprocess.run([convert, "-size", "12x10", "xc:blue", str(path)], check=True, timeout=15, capture_output=True)
        self.assertEqual(self.inspect(path, "--page", "0")["backend"], "imagemagick")
        tiff = self.root / "two-pages.tiff"
        subprocess.run([convert, "-size", "12x10", "xc:red", "xc:blue", str(tiff)], check=True, timeout=15, capture_output=True)
        result = self.inspect(tiff, "--page", "1")
        self.assertEqual(result["pageCount"], 2)
        self.assertEqual(result["render"]["page"], 1)

    def test_epub_chapter_order(self):
        path = self.root / "book.epub"
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("mimetype", "application/epub+zip")
            archive.writestr("META-INF/container.xml", '<container><rootfiles><rootfile full-path="OEBPS/book.opf"/></rootfiles></container>')
            archive.writestr("OEBPS/book.opf", '<package><manifest><item id="one" href="one.xhtml"/><item id="two" href="two.xhtml"/></manifest><spine><itemref idref="one"/><itemref idref="two"/></spine></package>')
            archive.writestr("OEBPS/one.xhtml", "<html><body><h1>Chapter one</h1></body></html>")
            archive.writestr("OEBPS/two.xhtml", "<html><body><h1>الفصل الثاني</h1></body></html>")
        result = self.inspect(path, "--chunk", "1")
        self.assertEqual(result["backend"], "epub")
        self.assertIn("الفصل الثاني", result["text"])

    def test_audio_metadata(self):
        path = self.root / "silence.wav"
        with wave.open(str(path), "wb") as audio:
            audio.setnchannels(1)
            audio.setsampwidth(2)
            audio.setframerate(8000)
            audio.writeframes(b"\0\0" * 8000)
        result = self.inspect(path)
        self.assertEqual(result["backend"], "media-audio")
        self.assertIn("8000 Hz", result["text"])

    def test_video_frame(self):
        ffmpeg = shutil.which("ffmpeg")
        if not ffmpeg:
            self.skipTest("FFmpeg fixture generator is unavailable")
        path = self.root / "video.mp4"
        subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-f", "lavfi", "-i", "color=c=red:s=160x120:d=1", "-c:v", "mpeg4", str(path)], check=True, timeout=15)
        result = self.inspect(path, "--page", "0", "--width", "113")
        self.assertEqual(result["backend"], "media-video")
        self.assertEqual(result["render"]["page"], 0)
        self.assertEqual((result["render"]["width"], result["render"]["height"]), (113, 84))

    def test_video_modes_and_saved_preference(self):
        ffmpeg = shutil.which("ffmpeg")
        if not ffmpeg:
            self.skipTest("FFmpeg fixture generator is unavailable")
        path = self.root / "video.mp4"
        subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-f", "lavfi", "-i",
                        "testsrc2=s=160x120:d=4", "-c:v", "mpeg4", str(path)], check=True, timeout=15)
        sequence = self.inspect(path, "--video-preview", "frame-sequence", "--page", "3")
        self.assertEqual(sequence["pageCount"], 4)
        self.assertEqual(sequence["render"]["page"], 3)
        self.assertEqual(sequence["videoPreviewMode"], "frame-sequence")
        single = self.inspect(path, "--video-preview", "single-frame", "--page", "0")
        self.assertEqual(single["pageCount"], 1)
        self.assertEqual(single["videoPreviewMode"], "single-frame")
        self.assertGreater(single["render"]["width"], 0)
        invalid_page = subprocess.run([INSPECT, "--video-preview", "single-frame", "--page", "1", str(path)],
                                      capture_output=True, text=True, timeout=20, env=self.environment)
        self.assertNotEqual(invalid_page.returncode, 0)
        self.assertIn("Invalid video frame request", invalid_page.stderr)
        config = Path(self.environment["XDG_CONFIG_HOME"]) / "Winix" / "Preview.ini"
        config.parent.mkdir(parents=True, exist_ok=True)
        config.write_text("[video]\npreviewMode=single-frame\n")
        self.assertEqual(self.inspect(path)["pageCount"], 1)
        # A command-line override is per session and does not overwrite settings.
        self.assertEqual(self.inspect(path, "--video-preview", "frame-sequence")["pageCount"], 4)
        self.assertIn("single-frame", config.read_text())
        audio = self.root / "audio.wav"
        with wave.open(str(audio), "wb") as output:
            output.setnchannels(1)
            output.setsampwidth(2)
            output.setframerate(8000)
            output.writeframes(b"\0\0" * 8000)
        self.assertEqual(self.inspect(audio)["backend"], "media-audio")

    def test_video_single_frame_cover_policy(self):
        ffmpeg = shutil.which("ffmpeg")
        if not ffmpeg:
            self.skipTest("FFmpeg fixture generator is unavailable")

        def generate(*arguments):
            subprocess.run([ffmpeg, "-v", "error", "-nostdin", *map(str, arguments)],
                           check=True, capture_output=True, timeout=20)

        def render(path, mode="single-frame", page=0, width=500):
            output = self.root / (path.name + "." + mode + ".png")
            result = self.inspect(path, "--video-preview", mode, "--page", str(page),
                                  "--width", str(width), "--output", str(output))
            pixel = subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-i", str(output),
                                    "-vf", "scale=1:1", "-frames:v", "1", "-f", "rawvideo",
                                    "-pix_fmt", "rgb24", "-"], check=True, capture_output=True, timeout=10).stdout
            self.assertEqual(len(pixel), 3)
            return result, tuple(pixel)

        def matroska(name, *attachments):
            path = self.root / name
            arguments = ["-i", timeline, "-c", "copy"]
            for index, attachment in enumerate(attachments):
                arguments.extend(["-attach", attachment, f"-metadata:s:t:{index}", "mimetype=image/png",
                                  f"-metadata:s:t:{index}", "filename=" + attachment.name])
            generate(*arguments, path)
            return path

        timeline = self.root / "timeline.mp4"
        # 10% is red, 20% is green; every frame is a keyframe.
        generate("-f", "lavfi", "-i", "color=c=red:s=160x120:r=10:d=10,"
                 "drawbox=color=lime:t=fill:enable='gte(t,1.8)'", "-c:v", "mpeg4", "-g", "1", timeline)
        sampled, pixel = render(timeline)
        self.assertEqual(sampled["previewSource"], "video-frame")
        self.assertAlmostEqual(sampled["sampleTimeSeconds"], 2.0)
        self.assertGreater(pixel[1], 200)
        self.assertLess(pixel[0], 30)

        cover = self.root / "cover.png"
        self.write_png(cover, 640, 360, (0, 0, 255))
        covered = self.root / "covered.mp4"
        generate("-i", timeline, "-i", cover, "-map", "0:v", "-map", "1:v", "-c", "copy",
                 "-disposition:v:1", "attached_pic", covered)
        result, pixel = render(covered)
        self.assertEqual(result["previewSource"], "embedded-cover")
        self.assertEqual(result["pageCount"], 1)
        self.assertEqual((result["pageWidth"], result["pageHeight"]), (640, 360))
        self.assertEqual(result["render"]["width"], 500)
        self.assertTrue(result["nativePixels"])
        self.assertGreater(pixel[2], 200)
        self.assertLess(pixel[1], 30)
        sequence, pixel = render(covered, "frame-sequence")
        self.assertEqual(sequence["previewSource"], "frame-sequence")
        self.assertEqual(sequence["pageCount"], 10)
        self.assertEqual((sequence["pageWidth"], sequence["pageHeight"]), (160, 120))
        self.assertGreater(pixel[0], 200)
        self.assertLess(pixel[2], 30)
        self.assertGreater(render(covered, "frame-sequence", page=9)[1][1], 200)

        audio_cover = self.root / "audio-cover.m4a"
        generate("-f", "lavfi", "-i", "anullsrc=r=8000:cl=mono", "-i", cover, "-t", "2",
                 "-map", "0:a", "-map", "1:v", "-c:a", "aac", "-c:v", "copy",
                 "-disposition:v:0", "attached_pic", audio_cover)
        for mode in ("single-frame", "frame-sequence"):
            result, pixel = render(audio_cover, mode)
            self.assertEqual(result["previewSource"], "embedded-cover")
            self.assertEqual(result["pageCount"], 1)
            self.assertGreater(pixel[2], 200)

        landscape = self.root / "cover_land.png"
        self.write_png(landscape, 320, 180, (255, 0, 0))
        preferred = matroska("named-covers.mkv", cover, landscape)
        result, pixel = render(preferred)
        self.assertEqual(result["previewSource"], "embedded-cover")
        self.assertEqual((result["pageWidth"], result["pageHeight"]), (320, 180))
        self.assertGreater(pixel[0], 200)
        self.assertLess(pixel[2], 30)

        # Unnamed covers use encoded size, preserving the larger cover.
        unnamed = self.root / "unnamed-covers.mp4"
        generate("-i", timeline, "-i", landscape, "-i", cover, "-map", "0:v", "-map", "1:v",
                 "-map", "2:v", "-c", "copy", "-disposition:v:1", "attached_pic",
                 "-disposition:v:2", "attached_pic", unnamed)
        self.assertGreater(render(unnamed)[1][2], 200)

        # Invalid preferred cover: use the next readable cover, then the video.
        landscape.write_bytes(landscape.read_bytes()[:40])
        self.assertGreater(render(matroska("bad-preferred.mkv", cover, landscape))[1][2], 200)
        result, pixel = render(matroska("bad-only.mkv", landscape))
        self.assertEqual(result["previewSource"], "video-frame")
        self.assertGreater(pixel[1], 200)

        # An oversized encoded cover is skipped without decoding it.
        with landscape.open("wb") as output:
            output.write(cover.read_bytes())
            output.truncate(32 * 1024 * 1024 + 1)
        result, pixel = render(matroska("oversized-cover.mkv", landscape))
        self.assertEqual(result["previewSource"], "video-frame")
        self.assertGreater(pixel[1], 200)

        self.write_png(cover, 3000, 3000, (0, 0, 255))
        high_resolution = matroska("large-cover.mkv", cover)
        result, pixel = render(high_resolution, width=8192)
        self.assertEqual(result["previewSource"], "embedded-cover")
        self.assertEqual((result["render"]["width"], result["render"]["height"]), (2048, 2048))
        self.assertLessEqual(result["render"]["width"] * result["render"]["height"] * 4, 16 * 1024 * 1024)
        self.assertGreater(pixel[2], 200)

    def test_video_thumbnail_provider_policies(self):
        ffmpeg = shutil.which("ffmpeg")
        if not ffmpeg:
            self.skipTest("FFmpeg fixture generator is unavailable")
        path = self.root / "long-gop.mp4"
        subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-f", "lavfi", "-i",
                        "testsrc2=s=160x120:r=10:d=12", "-c:v", "mpeg4", "-g", "50",
                        "-sc_threshold", "1000000000", str(path)], check=True, capture_output=True, timeout=15)
        data = {}
        for provider in ("exact-position", "ffmpegthumbs", "totem"):
            result = self.inspect(path, "--video-preview", "single-frame", "--thumbnail-policy", provider, "--page", "0")
            self.assertEqual(result["thumbnailPolicy"]["provider"], provider)
            data[provider] = result
        self.assertAlmostEqual(data["exact-position"]["sampleTimeSeconds"], 2.4, places=1)
        self.assertEqual(data["ffmpegthumbs"]["sampleTargetSeconds"], 2)
        self.assertGreater(data["ffmpegthumbs"]["sampleTimeSeconds"], 2.4)
        self.assertEqual(data["totem"]["sampleTargetSeconds"], 4)
        self.assertLess(data["totem"]["sampleTimeSeconds"], 2.4)
        sequence = self.inspect(path, "--video-preview", "frame-sequence", "--thumbnail-policy", "totem", "--page", "11")
        self.assertEqual(sequence["pageCount"], 12)
        self.assertEqual(sequence["render"]["page"], 11)
        fallback = self.root / "black-opening.mp4"
        subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-f", "lavfi", "-i",
                        "color=c=black:s=160x120:r=10:d=12,drawbox=color=lime:t=fill:enable='gte(t,6)'",
                        "-c:v", "mpeg4", "-g", "1", str(fallback)], check=True, capture_output=True, timeout=15)
        result = self.inspect(fallback, "--video-preview", "single-frame", "--thumbnail-policy", "totem", "--page", "0")
        self.assertEqual(result["sampleTargetSeconds"], 8)
        self.assertAlmostEqual(result["sampleTimeSeconds"], 8, places=1)

    def test_archive_without_extension(self):
        path = self.root / "container.unknown"
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("../outside.txt", "never extract")
            archive.writestr("folder/readme.txt", "hello")
        result = self.inspect(path)
        self.assertEqual(result["backend"], "archive")
        self.assertIn("../outside.txt", result["text"])
        self.assertFalse((self.root.parent / "outside.txt").exists())

    def test_binary_fallback(self):
        path = self.root / "payload.bin"
        path.write_bytes(b"\x00\x01\x02\xff")
        result = self.inspect(path)
        self.assertEqual(result["backend"], "hex")
        self.assertIn("00 01 02 ff", result["text"])

    def test_markdown_formatted_model(self):
        secret = self.root / "private.png"
        secret.write_text("DO-NOT-READ-THIS-RESOURCE")
        path = self.root / "formatted.md"
        path.write_text("# Heading\n\n**bold** and *italic* and ~~strike~~ and `code`\n\n"
                        "مرحبا بالعالم\n\n- first\n- second\n\n"
                        "| Name | Value |\n| --- | --- |\n| One | Two |\n\n"
                        f"![Image label]({secret.as_uri()})\n\n"
                        "[A link](https://example.com/target)\n")
        result = self.inspect(path, "--formatted")
        self.assertEqual(result["formattedTextVersion"], 1)
        document = result["document"]
        self.assertEqual(document["version"], 1)
        elements = document["elements"]
        self.assertEqual(elements[0]["heading"], 1)
        runs = [run for item in elements if item["type"] == "block" for run in item["runs"]]
        self.assertIn(["bold", 1], runs)
        self.assertIn(["italic", 2], runs)
        self.assertIn(["strike", 4], runs)
        self.assertTrue(any(text == "code" and flags & 8 for text, flags in runs))
        self.assertIn(["مرحبا بالعالم", 0], runs)
        self.assertIn(["Image label", 0], runs)
        self.assertTrue(any(item.get("list", 0) for item in elements))
        table = next(item for item in elements if item["type"] == "table")
        self.assertEqual(table["columns"], 2)
        self.assertEqual(table["rows"][0][0][0]["runs"], [["Name", 1]])
        serialized = json.dumps(document)
        self.assertNotIn("file://", serialized)
        self.assertNotIn("https://example.com/target", serialized)
        self.assertNotIn("DO-NOT-READ-THIS-RESOURCE", serialized)

    def test_markdown_complexity_falls_back_to_source(self):
        for content in ("**paragraph**\n\n" * 16385, "x" * 32769):
            with self.subTest(length=len(content)):
                path = self.root / "complex.md"
                path.write_text(content)
                result = self.inspect(path)
                self.assertEqual(result["backend"], "text")
                self.assertIn("structure limits", result["formattedFallbackReason"])
                self.assertTrue(result["text"])

    def test_markdown_render(self):
        path = self.root / "readme.md"
        path.write_text("# Preview\n\nمرحبا بالعالم\n\n- one\n- two\n")
        output = self.root / "page.png"
        result = self.inspect(path, "--page", "0", "--output", str(output))
        self.assertEqual(result["backend"], "markdown")
        self.assertTrue(output.read_bytes().startswith(b"\x89PNG"))

        # Markdown above the formatted limit remains readable as plain source.
        with path.open("r+b") as document:
            document.seek(0, os.SEEK_END)
            document.write(b" " * (2 * 1024**2 - document.tell() + 1))
        source = self.inspect(path)
        self.assertEqual(source["backend"], "text")
        self.assertTrue(source["text"].startswith("# Preview\n"))

    @staticmethod
    def write_png(path, width, height, color=(0x35, 0x75, 0x95)):
        import struct
        import zlib
        def chunk(kind, data):
            return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
        compressor = zlib.compressobj()
        row = b"\x00" + bytes(color) * width
        data = b"".join(compressor.compress(row) for _ in range(height)) + compressor.flush()
        path.write_bytes(b"\x89PNG\r\n\x1a\n"
                         + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                         + chunk(b"IDAT", data) + chunk(b"IEND", b""))

    def test_high_resolution_and_pixel_budget(self):
        path = self.root / "high-resolution.png"
        self.write_png(path, 3000, 3000)
        for width in (2048, 8192):
            with self.subTest(width=width):
                render = self.inspect(path, "--page", "0", "--width", str(width))["render"]
                self.assertEqual((render["width"], render["height"]), (2048, 2048))
                self.assertLessEqual(render["width"] * render["height"] * 4, 16 * 1024 * 1024)

    @staticmethod
    def write_psd(path, width, height):
        import struct
        # A merged RGB image, with PackBits-compressed constant-color rows.
        # Keep the fixture small on disk while exercising full-frame decoding.
        rows = []
        for color in (0x35, 0x75, 0x95):
            row = bytearray()
            remaining = width
            while remaining:
                count = min(128, remaining)
                row.extend((0 if count == 1 else 257 - count, color))
                remaining -= count
            rows.append(bytes(row))
        with path.open("wb") as image:
            image.write(struct.pack(">4sH6sHIIHH", b"8BPS", 1, b"\0" * 6, 3, height, width, 8, 3))
            image.write(struct.pack(">IIIH", 0, 0, 0, 1))
            for row in rows:
                image.write(struct.pack(">H", len(row)) * height)
            for row in rows:
                image.write(row * height)

    def test_standalone_image_allocation_budget(self):
        for extension, writer in (("png", self.write_png), ("psd", self.write_psd)):
            if extension == "psd":
                capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"],
                    text=True, timeout=20, env=self.environment))
                if "psd" not in capabilities["imageFormatKeys"]:
                    continue
            with self.subTest(extension=extension):
                path = self.root / ("large." + extension)
                # About 161 MiB at 32 bits per pixel: above 96, below 192 MiB.
                writer(path, 8639, 4881)
                result = self.inspect(path, "--page", "0", "--width", "8192")
                self.assertEqual(result["backend"], "image")
                self.assertEqual((result["pageWidth"], result["pageHeight"]), (8639, 4881))
                render = result["render"]
                self.assertGreater(render["width"], 2000)
                self.assertLessEqual(render["width"] * render["height"] * 4, 16 * 1024 * 1024)

                # A 200 MiB frame must still be rejected even at a tiny
                # requested output size: these readers first decode in full.
                writer(path, 8192, 6400)
                rejected = subprocess.run([INSPECT, "--page", "0", "--width", "100", str(path)],
                    capture_output=True, text=True, timeout=20, env=self.environment)
                self.assertEqual(rejected.returncode, 1, rejected.stderr)
                self.assertIn("within the preview limits", rejected.stderr)

                # A truncated, otherwise valid large-image header must fail
                # through the decoder rather than terminating the worker.
                writer(path, 8639, 4881)
                with path.open("r+b") as image:
                    image.truncate(128)
                damaged = subprocess.run([INSPECT, "--page", "0", str(path)],
                    capture_output=True, text=True, timeout=20, env=self.environment)
                self.assertEqual(damaged.returncode, 1, damaged.stderr)
                self.assertIn("within the preview limits", damaged.stderr)

    def test_embedded_image_keeps_lower_allocation_budget(self):
        path = self.root / "large.png"
        self.write_png(path, 8639, 4881)
        comic = self.root / "embedded.cbz"
        with zipfile.ZipFile(comic, "w", zipfile.ZIP_STORED) as archive:
            archive.write(path, "page.png")
        result = subprocess.run([INSPECT, "--page", "0", str(comic)], capture_output=True,
            text=True, timeout=20, env=self.environment)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("could not render this page", result.stderr)

    def test_native_pixels_and_tall_image(self):
        for width, height in ((80, 40), (100, 4000)):
            with self.subTest(size=(width, height)):
                path = self.root / "native.png"
                self.write_png(path, width, height)
                result = self.inspect(path, "--page", "0", "--width", "1500")
                self.assertTrue(result["nativePixels"])
                self.assertEqual((result["render"]["width"], result["render"]["height"]), (width, height))

    def test_portrait_uses_requested_pixel_width(self):
        path = self.root / "portrait.png"
        self.write_png(path, 1122, 1402)
        render = self.inspect(path, "--page", "0", "--width", "555")["render"]
        self.assertEqual(render["width"], 555)
        self.assertLess(abs(render["height"] - 555 * 1402 / 1122), 1)

    def test_vector_image_rerenders_above_declared_size(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if "svg" not in capabilities["imageFormatKeys"]:
            self.skipTest("The Qt SVG image reader is unavailable")
        path = self.root / "vector.svg"
        path.write_text('<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">'
                        '<circle cx="50" cy="50" r="40" fill="blue"/></svg>')
        result = self.inspect(path, "--page", "0", "--width", "555")
        self.assertFalse(result["nativePixels"])
        self.assertEqual((result["render"]["width"], result["render"]["height"]), (555, 555))

    def test_large_vector_preview_bounds(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if "svg" not in capabilities["imageFormatKeys"]:
            self.skipTest("The Qt SVG image reader is unavailable")
        path = self.root / "large.svg"
        path.write_text('<svg xmlns="http://www.w3.org/2000/svg" width="800" height="1600">'
                        '<!--' + 'x' * (512 * 1024) + '-->'
                        '<rect width="800" height="1600" fill="red"/></svg>')
        render = self.inspect(path, "--page", "0", "--width", "2000")["render"]
        self.assertEqual((render["width"], render["height"]), (384, 768))

    def test_icon_pages_without_reader_dimensions(self):
        import struct

        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if "icns" not in capabilities["imageFormatKeys"]:
            self.skipTest("The Qt ICNS image reader is unavailable")
        entries = []
        for tag, size in ((b"icp4", 16), (b"icp5", 32)):
            png = self.root / f"{size}.png"
            self.write_png(png, size, size)
            data = png.read_bytes()
            entries.append(struct.pack(">4sI", tag, len(data) + 8) + data)
        path = self.root / "icons.icns"
        data = b"".join(entries)
        path.write_bytes(struct.pack(">4sI", b"icns", len(data) + 8) + data)
        first = self.inspect(path, "--page", "0")
        self.assertEqual(first["pageCount"], 2)
        self.assertEqual((first["pageWidth"], first["pageHeight"]), (16, 16))
        self.assertEqual((first["render"]["width"], first["render"]["height"]), (16, 16))
        second = self.inspect(path, "--page", "1")["render"]
        self.assertEqual((second["width"], second["height"]), (32, 32))

    def test_large_tiff_page_uses_bounded_reader(self):
        magick = shutil.which("magick")
        if not magick:
            self.skipTest("ImageMagick fixture generator is unavailable")
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if "tiff" not in capabilities["imageFormatKeys"]:
            self.skipTest("The Qt TIFF image reader is unavailable")
        path = self.root / "large.tiff"
        subprocess.run([magick, "-size", "5000x5200", "xc:blue", "-depth", "8",
                        "-type", "TrueColor", "-compress", "Zip", str(path)], check=True, timeout=20)
        for suffix in (".tiff", ".dng"):
            with self.subTest(suffix=suffix):
                if path.suffix != suffix:
                    path = path.rename(path.with_suffix(suffix))
                result = self.inspect(path, "--page", "0", "--width", "500")
                self.assertEqual((result["pageWidth"], result["pageHeight"]), (5000, 5200))
                self.assertEqual((result["render"]["width"], result["render"]["height"]), (500, 520))

    def test_eps_preview_and_file_access_restrictions(self):
        capabilities = json.loads(subprocess.check_output([INSPECT, "--capabilities"], text=True, timeout=20))
        if not capabilities["epsRendering"]:
            self.skipTest("The Ghostscript 10 EPS backend is unavailable")
        self.assertFalse(capabilities["externalDecoders"])
        path = self.root / "sample.eps"
        header = "%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 10 20 110 70\n%%EndComments\n"
        body = "(EPS must not write to the IPC stream) print\n1 0 0 setrgbcolor 10 20 100 50 rectfill\nshowpage\n%%EOF\n"
        path.write_text(header + body)
        result = self.inspect(path, "--page", "0", "--width", "200")
        self.assertEqual(result["backend"], "eps")
        self.assertEqual((result["pageWidth"], result["pageHeight"]), (100, 50))
        self.assertEqual((result["render"]["width"], result["render"]["height"]), (200, 100))

        path.write_text(header + "(/usr/share/mime/magic) (r) file closefile\n" + body)
        result = subprocess.run([INSPECT, "--page", "0", str(path)], capture_output=True,
                                text=True, timeout=20, env=self.environment)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("Ghostscript could not render", result.stderr)

    def test_markdown_high_resolution(self):
        path = self.root / "detail.md"
        path.write_text("# Fine details\n\nمرحبا بالعالم\n")
        render = self.inspect(path, "--page", "0", "--width", "1800")["render"]
        self.assertGreater(render["width"], 1600)
        self.assertGreater(render["height"], 2400)
        self.assertLessEqual(render["width"] * render["height"] * 4, 16 * 1024 * 1024)

    def test_image_content_detection(self):
        import struct
        import zlib
        def png_chunk(kind, data):
            return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
        image = b"\x89PNG\r\n\x1a\n"
        image += png_chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0))
        image += png_chunk(b"IDAT", zlib.compress(b"\x00\xff\x00\x00"))
        image += png_chunk(b"IEND", b"")
        path = self.root / "image.strange"
        path.write_bytes(image)
        self.assertEqual(self.inspect(path, "--page", "0")["backend"], "image")
        comic = self.root / "pages.cbz"
        with zipfile.ZipFile(comic, "w") as archive:
            archive.writestr("002.png", image)
            archive.writestr("001.png", image)
        result = self.inspect(comic, "--page", "1")
        self.assertEqual(result["backend"], "comic")
        self.assertEqual(result["pageCount"], 2)

    def test_fifo_rejected_promptly(self):
        path = self.root / "pipe.txt"
        os.mkfifo(path)
        result = subprocess.run([INSPECT, str(path)], capture_output=True, text=True, timeout=3)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("regular file", result.stderr)

    def test_capabilities_include_jsx_and_tsx(self):
        result = subprocess.run([INSPECT, "--capabilities"], capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        data = json.loads(result.stdout)
        patterns = {pattern for definition in data["syntaxDefinitions"] for pattern in definition["fileNamePatterns"]}
        self.assertTrue({"*.html", "*.css", "*.js", "*.jsx", "*.tsx"}.issubset(patterns))
        self.assertFalse(data["network"])


unittest.main()
