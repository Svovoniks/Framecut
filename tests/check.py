"""Check actual pixels, file permissions, stream contents and Overview transitions."""
import json
import math
from PIL import Image, ImageChops
from pathlib import Path
import re
import subprocess
import sys

scenario = sys.argv[1]
root = Path.home()
kwin63 = Path("build/kwin/effects/plugins/target").read_text().split()[1].startswith("6.3.")
images = sorted((root / "Pictures/Screenshots").glob("Screenshot*.png"))
movies = sorted((root / "Videos/Recordings").glob("*.mp4"))
log = (root / "kwin.log").read_text()
changes = re.findall(r'Full-screen effect changed "([^ ]+)', log)
expected = [] if scenario in ("markup", "options", "record-clicks", "freeze") else ["KWin::OverviewEffect"]
if scenario == "conflict":
    expected += ["desktop", "KWin::OverviewEffect"]
if scenario in ("suite", "record", "record-window", "window", "outputs", "clipboard"):
    expected.append("desktop")
assert changes == expected, changes
if scenario == "recovery":
    assert log.count("Framecut:") == 1 and "No such file" in log, [line for line in log.splitlines() if "Framecut:" in line]
elif scenario == "clipboard":
    assert log.count("Framecut:") == 1 and "Unable to copy screenshot to clipboard" in log, log
else:
    assert "Framecut:" not in log, [line for line in log.splitlines() if "Framecut:" in line]
for file in images + movies:
    assert file.stat().st_mode & 0o077 == 0, file
    assert ".part." not in file.name

def run(*args):
    return subprocess.check_output(args)

def size(path):
    return run("magick", "identify", "-ping", "-format", "%wx%h", path).decode()

def pixel(name, x, y):
    return run("magick", root / (name + ".png"), "-crop", f"1x1+{x}+{y}", "-depth", "8", "rgb:-")[:3]

def colors_of(image):
    return image.get_flattened_data() if hasattr(image, "get_flattened_data") else image.getdata()

def check_icon(name, x, y):
    """Verify the two lavender panes in KDE's actual 22 px icon."""
    box = Image.open(root / (name + ".png")).convert("RGB").crop((x-11, y-11, x+11, y+11))
    colors = list(colors_of(box))
    assert sum(b > 225 and b - r > 30 and r > 120 and g > 100 for r, g, b in colors) >= 125, name
    assert sum(125 < r < 171 and 110 < g < 185 and b > 220 for r, g, b in colors) >= 10, name
    assert sum(185 < r < 222 and 180 < g < 225 and b > 225 for r, g, b in colors) >= 15, name

def check_frozen(name, path, x, y, margin=20):
    """Compare the exported pixels with the selected area, away from its border."""
    frame = Image.open(root / (name + ".png")).convert("RGB")
    saved = Image.open(path).convert("RGB")
    inside = (margin,margin,saved.width-margin,saved.height-margin)
    actual = frame.crop((x,y,x+saved.width,y+saved.height)).crop(inside)
    assert not ImageChops.difference(actual,saved.crop(inside)).getbbox(), name
    return actual.tobytes()

def check_rect(name, x, y, w, h, scale=1):
    """Check all four edges in display pixels, away from the circular handles."""
    im = Image.open(root / (name + ".png")).convert("RGB")
    l,t,r,b = [math.floor(v*scale+.5) for v in (x,y,x+w,y+h)]
    for i, j in ((l, t+(b-t)//3), (r-1, t+(b-t)*2//3), (l+(r-l)//3,t), (l+(r-l)*2//3,b-1)):
        assert min(im.getpixel((i,j))) >= 225, (name,i,j,im.getpixel((i,j)))

def check_mode(name, selected):
    im = Image.open(root / (name + ".png")).convert("L")
    for mode, x in enumerate((400, 442, 483, 536, 578, 619)):
        level = im.getpixel((x-11, 723)) - im.getpixel((x-11, 716))
        assert (level > 30) == (mode == selected), (name, mode, level)

def check_marks(name, rows, selected):
    im = Image.open(root / (name + ".png")).convert("L")
    for i, y in enumerate(rows):
        box = im.crop((651, y - 6, 665, y + 6))
        white = sum(box.histogram()[210:])
        assert (white > 6) == (i in selected), (name, i, white)

def check_audio(name, selected):
    check_marks(name, (633,659,685), {selected})

def check_action(name, y=739, scale=1):
    im = Image.open(root / (name + ".png")).convert("L")
    label = im.crop(tuple(round(i*scale) for i in (785, y-9, 845, y+9)))
    assert sum(label.histogram()[175:]) > 50 * scale**2, name

def check_shadow(full, partial, box):
    a, b = [Image.open(root / (name + ".png")).convert("RGB").crop(box) for name in (full, partial)]
    assert max(hi for lo,hi in ImageChops.difference(a,b).getextrema()) <= 2, (full, partial)

def check_arrow(name, x, y, scale=1):
    """Compare the final KWin framebuffer with the installed theme at the event hotspot."""
    theme, hx, hy, dpr = (root / "arrow.info").read_text().split()
    image = Image.open(root / (name + ".png")).convert("RGB")
    sprite = Image.open(root / "arrow.png").convert("RGBA")
    sx, sy = x - float(hx), y - float(hy)
    x0, y0, x1, y1 = [math.floor(v*scale + .5) for v in
                      (sx, sy, sx + sprite.width/float(dpr), sy + sprite.height/float(dpr))]
    # GL_LINEAR samples the four nearest texels at the destination pixel
    # centre. Pillow resize also low-pass filters when downsampling, so use
    # the affine sampler for a mixed-DPI cursor on the lower-density output.
    w, h = x1-x0, y1-y0
    sprite = sprite.transform((w,h), Image.Transform.AFFINE,
                              (sprite.width/w,0,0,0,sprite.height/h,0), Image.Resampling.BILINEAR)
    actual = image.crop((x0, y0, x1, y1))
    # Ignore translucent shadow pixels. Test both the outline and the solid fill.
    samples = [(sprite.getpixel((i,j)), actual.getpixel((i,j))) for i in range(sprite.width)
               for j in range(sprite.height) if sprite.getpixel((i,j))[3] >= 225]
    errors = [max(abs(c[k]-pixel[k]) for k in range(3)) for c,pixel in samples]
    assert len(samples) >= 50, (theme, name, len(samples))
    assert sum(errors) / len(errors) < 14, (name, theme, sum(errors) / len(errors))
    assert sum(d <= 40 for d in errors) >= .9 * len(errors), (name, theme, errors)

def check_video(path, dims, audio):
    tracks = json.loads(run("ffprobe","-v","error","-show_streams","-of","json",path))["streams"]
    codec = "h264" if b" libx264 " in run("ffmpeg", "-hide_banner", "-encoders") else "mpeg4"
    assert [s["codec_name"] for s in tracks] == ([codec, "aac"] if audio else [codec])
    video = tracks[0]
    assert (video["width"],video["height"]) == dims
    assert int(video["nb_frames"]) > 15 and float(video["duration"]) > 1
    hashes = run("ffmpeg","-v","error","-i",path,"-vf","fps=4,scale=96:-1","-an","-f","framemd5","-")
    assert len({line.split(b",")[-1] for line in hashes.splitlines() if not line.startswith(b"#")}) >= 3
    if audio:
        assert abs(float(video["duration"]) - float(tracks[1]["duration"])) < 0.4
        data = run("ffmpeg","-v","error","-i",path,"-vn","-ac","1","-ar","8000","-f","s16le","-")
        samples = memoryview(data).cast("h")
        assert max(samples) > 300
        # The isolated sink plays a 623 Hz tone.
        freq = sum(a <= 0 < b for a,b in zip(samples,samples[1:])) * 8000 / len(samples)
        assert 500 < freq < 680, freq
    print(f"Verified {dims[0]}x{dims[1]} video, {video['nb_frames']} frames, audio={audio}")

sizes = list(map(size,images))
shot_rows = (297,323,349,375,401,461,487,513,573,599,659,685)
if scenario in ("probe", "suite"):
    assert sizes[0] == "570x480"
    assert pixel("initial",40,350)[0] > pixel("during",40,350)[0] + 40
    assert pixel("cancelled",40,350) == pixel("initial",40,350)
    for frame in ("during", "later"):
        assert min(pixel(frame,230,360)) > 225 and min(pixel(frame,799,500)) > 225
    # Leave a margin for the outline and crosshair. Verify the same actual
    # pixels are on screen across repaints and in the exported PNG.
    inside = (250,150,780,590)
    frozen = check_frozen("during", images[0], 230, 130)
    check_frozen("later", images[0], 230, 130)
    assert Image.open(root / "cancelled.png").convert("RGB").crop(inside).tobytes() != frozen
    check_action("panel")
if scenario == "freeze":
    assert sizes == ["810x520","1200x800","720x468"], sizes
    # The first image must still contain the client at its former position.
    assert pixel("resumed",700,450) == b"\x00\x00\x00"
    def subject(name):
        path = name if isinstance(name, Path) else root / (name+".png")
        return Image.open(path).convert("RGB").crop((380,290,820,540)).tobytes()
    first = Image.open(images[0]).convert("RGB").crop((200,170,640,420))
    assert sum(b > 95 and b-r > 60 for r,g,b in colors_of(first)) > 80000
    assert subject("areaStart") == subject("fullStart") == subject("fullLater") == subject(images[1])
    assert subject("liveStart") != subject("liveLater")
    assert subject("areaAgain") != subject("areaStart")
    check_frozen("areaAgain", images[2], 240, 160)
    print("Verified shortcut-time capture, display freeze, live recording mode and fresh selection")
elif scenario == "settings":
    check_icon("settings", 284, 244)
    assert sizes == ["400x262"], sizes
    for frame in ("customPanel", "customOverview"):
        check_action(frame)
    assert len(movies) == 1
    check_video(movies[0], (1200,800), False)
    print("Verified KDE Apply, six disabled defaults, live remaps, selection switching and recording stop")
elif scenario == "reloadkeys":
    assert sizes == ["400x262", "418x218", "1200x800"], sizes
    assert len(movies) == 1
    print("Verified disabled and custom shortcuts after fresh login and reassigning the desktop action")
elif scenario == "conflict":
    assert sizes == ["1200x800"] and not movies, (sizes, movies)
    print("Verified preservation of an existing KDE shortcut, alternative binding and held-key capture")
elif scenario == "shortcuts":
    assert sizes == ["400x260"] * 4 + ["1200x800"] and not movies, (sizes, movies)
    for layout in range(4):
        check_action(f"panel{layout}")
    print("Verified number-row shortcuts on US, Russian, French and Russian Macintosh layouts")
elif scenario.startswith("cursor"):
    scale = {"cursor":1,"cursor125":1.25,"cursor165":1.65}[scenario]
    expected_theme = run("kreadconfig6", "--file", "kcminputrc", "--group", "Mouse", "--key", "cursorTheme").decode().strip()
    assert expected_theme and (root / "arrow.info").read_text().startswith(expected_theme + " ")
    assert not images and not movies
    points = {"topButton":(810,63), "desktopButton":(813,728), "popup":(684,657),
              "chosen":(611,728), "run":(826,730), "hint":(813,728)}
    for name,x in zip(("close","screen","window","area","record","recordWindow","video","details","capture"),
                      (341,401,442,483,536,578,619,691,813)):
        points[name] = (x,728)
    for name,(x,y) in points.items():
        check_arrow(name,x,y,scale)
    def rgb(name,x,y):
        return Image.open(root / (name + ".png")).getpixel((round(x*scale),round(y*scale)))[:3]
    check_action("alternate", 61, scale)
    assert rgb("alternate",860,734)[2] < 150
    assert min(rgb("resized",318,460)) > 220 and min(rgb("resized",600,278)) > 220
    check_action("start", 739, scale)
    check_action("run", 739, scale)
    print(f"Verified {len(points)} themed pointers at {scale:.0%}, toolbar placement and resize")
elif scenario == "remember":
    assert sizes == ["107x82","485x310","1200x800","560x396"], sizes
    for name in ("chosenArea","afterEscape","overviewArea","afterCapture","areaAfterDisplay","areaAfterWindow"):
        check_rect(name,145,150,485,310)
        check_mode(name, 2)
    check_mode("afterDisplay", 0)
    check_mode("afterWindow", 1)
    print("Verified completed menu drag, move, resize, Escape, interrupted drag and independent quick shots")
elif scenario == "reopen":
    assert sizes == ["107x82","485x310","1200x800","560x396","370x340"], sizes
    check_rect("afterLogin",740,300,370,340)
    check_mode("afterLogin", 5)
    check_audio("rememberedAudio", 1)
    check_rect("clamped",590,300,370,340,1.25)
    check_rect("layoutRestored",740,300,370,340)
    print("Verified exact area after a fresh KWin start, temporary scale change and return to Overview")
elif scenario == "probe":
    assert len(images) == 1
elif scenario == "suite":
    assert sizes == ["570x480","560x396","1200x800","450x365"], sizes
    assert (root / "clipboard.png").read_bytes() == images[0].read_bytes()
    assert (root / "edited-clipboard.png").read_bytes() != images[-1].read_bytes()
    assert size(root / "edited-clipboard.png") == sizes[-1]
    assert (root / "edited-clipboard.png").stat().st_size > 0
    assert len(movies)==1
    check_arrow("editHover",1140,746)
    check_video(movies[0],(720,468),True)
elif scenario == "record-window":
    assert not images and len(movies) == 2, movies
    check_mode("target", 4)
    check_mode("rememberedWindow", 4)
    # The test client's initial content is 560x360. The second recording
    # starts after resizing the outer frame to 560x396 with Breeze borders.
    check_video(movies[0], (560,360) if kwin63 else (560,396), True)
    check_video(movies[1], (558,360) if kwin63 else (560,396), False)
    # KWin 6.3 captures the client without the title bar at (65,100).
    y = 85 if kwin63 else 120
    live = Image.open(root / "movedClick.png").convert("RGB").crop((123,188,187,252))
    assert sum(min(rgb)>140 for rgb in colors_of(live)) > 65
    raw = run("ffmpeg", "-v", "error", "-i", movies[0], "-an", "-vf",
              f"fps=15,crop=64:64:58:{y-32},format=rgb24", "-f", "rawvideo", "-")
    step = 64*64*3
    rings = []
    for i in range(0,len(raw),step):
        im = Image.frombytes("RGB", (64,64), raw[i:i+step])
        rings.append(sum(min(rgb)>140 for rgb in colors_of(im)) > 65)
    assert sum(rings) >= 2 and not any(rings[-6:]), rings

    # Resize changes the aspect ratio. Only the middle of the movie should
    # have a black margin. The stopwatch covering the window must stay out.
    raw = run("ffmpeg", "-v", "error", "-i", movies[0], "-an", "-vf",
              "fps=5,scale=140:100,format=rgb24", "-f", "rawvideo", "-")
    step = 140*100*3
    frames = [Image.frombytes("RGB",(140,100),raw[i:i+step]) for i in range(0,len(raw),step)]
    margins = [im.getpixel((25,4))[2] < 20 for im in frames]
    assert sum(margins) >= 2 and not margins[0] and not margins[-1], margins
    def blue(im):
        return sum(b>90 and b-r>55 for r,g,b in colors_of(im))
    assert blue(frames[-1]) > 9000
    assert blue(Image.open(root / "covered.png").convert("RGB").crop((400,300,480,375))) < 200
    for name in ("preview", "onClose"):
        assert blue(Image.open(root / (name+".png")).convert("RGB").crop((938,595,1142,716))) > 5000
    print("Verified window selection, movement, resizing, clicks, occlusion and save on close")
elif scenario == "record-clicks":
    assert len(movies) == 3 and not images
    rows = (185,211,237,263,323,349,375,435,461,521,547,573,633,659,685)
    check_marks("videoMenu", rows, {0,4,7,8,9,12})
    check_marks("restoredClicks", rows, {0,4,7,8,9,13})
    for name, shown in (("press", True), ("faded", False)):
        patch = Image.open(root / (name + ".png")).convert("L").crop((248,268,312,332))
        assert (sum(patch.histogram()[110:]) > 75) == shown, name

    def check_ring(movie, x, y, enabled):
        # The pointer is hidden and these positions are on the black desktop.
        raw = run("ffmpeg", "-v", "error", "-i", movie, "-vf",
                  f"crop=64:64:{x-32}:{y-32},format=gray", "-f", "rawvideo", "-")
        frames = [raw[i:i+4096] for i in range(0,len(raw),4096)]
        assert len(frames) > 15
        visible = [sum(v > 110 for v in frame) > 75 for frame in frames]
        assert any(visible) == enabled and not visible[0] and not visible[-1], (movie,x,y)
        if enabled:
            assert sum(visible) >= 3
            # The inner disk must stay clear of the ring. KWin 6.3's
            # virtual output composites a software cursor at the hotspot.
            inner = 27 if kwin63 else 32
            assert all(frame[inner*64+inner] < 30 for frame in frames)

    check_ring(movies[0], 40, 140, False)
    check_ring(movies[1], 40, 140, True)
    check_ring(movies[1], 40, 280, True)
    check_ring(movies[1], 32, 360, False)
    check_ring(movies[2], 150, 160, True)
    print("Verified live and encoded clicks, fade, persistence, crop bounds and 125% scaling")
elif scenario == "record":
    assert len(movies)==2
    check_arrow("stopHover",1120,40)
    for name in ("movedBadge", "partialBadge"):
        assert pixel(name,102,96)[0] > 230
        if not kwin63:
            assert pixel(name,1125,35)[0] > 100
    check_shadow("movedBadge", "partialBadge", (65,78,100,124))
    check_shadow("recordingPreview", "partialPreview", (1167,640,1194,709))
    check_mode("rememberedDisplay", 3)
    check_mode("afterVideo", 5)
    check_audio("defaultAudio", 0)
    for name in ("recordingPreview", "folderHover"):
        thumb = Image.open(root / (name + ".png")).convert("RGB").crop((938,595,1142,716))
        assert sum(b > 95 and b-r > 60 for r,g,b in colors_of(thumb)) > 1000
    assert pixel("folderHover",1055,746)[2] > 200
    assert pixel("recordingPreview",1055,746)[2] < 100
    check_rect("afterVideo",300,250,660,378)
    check_video(movies[0],(1200,800),False)
    check_video(movies[1],(660,378),True)
    assert (pixel("fullrec",1125,35)[0] < 70) == (not kwin63)
    assert pixel("check",1125,35)[0] > 100
elif scenario == "markup":
    check_icon("blank", 78, 32)
    assert sizes == ["460x280"], sizes
    copies = sorted((root / "Pictures/Screenshots").glob("Annotated*.png"))
    assert len(copies) == 13
    versions = [root / f"layer{i}.png" for i in range(6,-1,-1)] + [root / f"redo{i}.png" for i in range(1,7)]
    for saved, clipboard in zip(copies, versions):
        assert saved.read_bytes() == clipboard.read_bytes()
        assert saved.stat().st_mode & 0o077 == 0
    assert (root / "layer0.png").read_bytes() == images[0].read_bytes()
    layers = [Image.open(root / f"layer{i}.png").convert("RGB") for i in range(7)]
    for i,region in enumerate([(30,10,120,93),(125,5,220,85),(249,15,350,93),(34,126,150,192),
                               (182,123,287,194),(287,125,373,188)]):
        delta = ImageChops.difference(layers[i],layers[i+1])
        bounds = delta.getbbox()
        assert bounds and bounds[0]>=region[0] and bounds[1]>=region[1] and bounds[2]<=region[2] and bounds[3]<=region[3], (i,bounds)
    assert layers[3].getpixel((300,55)) == layers[0].getpixel((300,55)), "box must be hollow"
    assert layers[5].getpixel((235,165)) == (0,0,0), "cover must be opaque"
    assert len(set(img.tobytes() for img in layers)) == 7
    print("Verified 6 distinct tools, 6 undos, 6 redos, 13 clipboard/file pairs and unchanged original")
elif scenario == "options":
    copies = sorted((root / "Documents").glob("Screenshot*.png"))
    assert not images and not movies and len(copies) == 2, copies
    assert [size(path) for path in copies] == ["1200x800", "720x468"]
    assert all(path.stat().st_mode & 0o077 == 0 for path in copies)
    check_mode("fresh", 2)
    check_marks("choices", shot_rows, {2,6,11})
    countdown = Image.open(root / "countdown.png").convert("L")
    assert countdown.getpixel((1062,44)) > 200  # cancel glyph
    assert sum(countdown.crop((1080,34,1168,54)).histogram()[180:]) >= 60
    # In the short menu the keyboard scrolls to the checked last row.
    short = Image.open(root / "shortMenu.png").convert("RGB")
    assert short.getpixel((1108,598))[2] > 190
    assert short.crop((702,586,728,610)).convert("L").getextrema()[1] > 210
    print("Verified menu settings, countdown, cancellation and immediate desktop shortcut")
elif scenario == "clipboard":
    assert sizes == ["720x468"] and not movies, sizes
    assert size(root / "noThumbnail.png") == size(root / "retried.png") == "720x468"
    check_frozen("beforeFailure", root / "retried.png", 240, 160)
    captured = [size(root / (name + ".png")) for name in ("area","region","window","desktop")]
    assert captured == ["720x468","428x304","560x396","1200x800"], captured
    check_marks("clipboardMenu", (323,349,375,401,427,487,513,539,599,625,685), {4,5,9})
    check_marks("recordingMenu", (185,211,237,263), {0})
    check_marks("fileMenu", shot_rows, {0,5,8,9})
    assert pixel("clipboardPreview",954,746)[1] > 150
    original, edited, restored = [Image.open(root / (name + ".png")).convert("RGB")
                                  for name in ("area", "edited", "restored")]
    assert original.size == edited.size == restored.size
    assert not ImageChops.difference(original, restored).getbbox()
    bounds = ImageChops.difference(original, edited).getbbox()
    assert bounds and 150 < bounds[0] < bounds[2] < 500 and 120 < bounds[1] < bounds[3] < 330, bounds
    print("Verified clipboard-only capture, editing, undo, Overview, clipboard recovery and return to file-only capture")
elif scenario == "interaction":
    assert sizes == ["480x320","480x320","505x290"] and not movies, (sizes,movies)
    assert (root / "unchanged.png").read_bytes() == images[0].read_bytes()
    # The second shot includes the cursor on the static background beside the client.
    cursor_box = (30,50,100,105)
    a,b = [Image.open(path).convert("RGB").crop(cursor_box) for path in images[:2]]
    assert ImageChops.difference(a,b).getbbox()
    check_marks("options", shot_rows, {0,5,8,9,11})
    check_marks("optionsRestored", shot_rows, {0,5,8,9,10})
    check_arrow("hover",1140,746)
    for name in ("moved","back"):
        assert min(pixel(name,180,310)) > 220 and min(pixel(name,659,320)) > 220
        assert min(pixel(name,384,160)) > 220 and min(pixel(name,511,479)) > 220
    check_action("repositioned", 61)
    assert pixel("through",862,733)[2] < 160
    def audio(name):
        # The saved area at the bottom moves the reopened controls to the top.
        y = 61 if name == "systemKeyboard" else 739
        return Image.open(root / (name+".png")).convert("L").crop((655,y-11,675,y+11)).point(lambda c: 255 if c>160 else 0).tobytes()
    check_action("systemKeyboard", 61)
    assert audio("micKeyboard") == audio("micCancel") != audio("systemKeyboard")
    print("Verified move, edge resize, mode persistence, menu cancellation, reverse drag, input release and reload")
elif scenario == "recovery":
    assert sizes == ["444x274","444x274"], sizes
    assert (root / "empty-clipboard.png").stat().st_size == 0
    assert (root / "recovered.png").read_bytes() == images[1].read_bytes()
    check_arrow("beforeTimeout",1140,746)
    check_arrow("heldPreview",1140,746)
    assert pixel("heldPreview",1118,744)[2] > 200
    # The longer success text extends beyond the saved-only message.
    def light_text(frame):
        stripe = Image.open(root / (frame + ".png")).crop((1042,743,1085,757)).convert("L")
        return sum(stripe.histogram()[175:])
    assert light_text("savedOnly") < 3 and light_text("copied") > 10
    print("Verified display change, helper failure, clipboard failure, preview expiry and recovery")
elif scenario == "startup":
    assert sizes == ["570x480"], sizes
    check_arrow("startup",813,728)
elif scenario == "upgrade":
    assert sizes == ["720x468"] and not movies, (sizes,movies)
    check_arrow("updated",813,728)
    check_arrow("afterRollback",813,728)
elif scenario == "install":
    assert sizes == ["320x240","1200x800"], sizes
    check_action("alias-panel")
elif scenario == "window":
    assert sizes == ["560x396","560x396"], sizes
elif scenario == "outputs":
    assert sizes == ["660x330","330x248","5247x2178","660x330","1980x1320"], sizes
    assert min(pixel("scaled",165,285)) > 225 and min(pixel("across",99,360)) > 225
    assert min(pixel("scaledOverview",248,285)) > 225
    check_frozen("scaledOverview", images[3], 248, 165, 30)
    check_arrow("secondButton",1203,1249)
    check_rect("secondReopen",100,120,536,310)
    assert min(pixel("seamLeft",1815,937)) > 225 and min(pixel("seamRight",199,530)) > 225
    check_rect("singleFallback",0,430,300,260,1.65)
elif scenario == "native":
    assert sizes == ["3072x1920","3072x1920","825x611"], sizes
    check_rect("nativeArea",100,130,500,370,1.65)
    check_frozen("nativeArea", images[2], 165, 215)
    assert len(movies)==1
    check_arrow("nativeCapture",1143,1093,1.65)
    check_arrow("nativeRecord",1143,1093,1.65)
    check_video(movies[0],(3072,1920),False)
elif scenario == "demo":
    assert sizes == ["650x420","560x396"],sizes
print(f"PASS {scenario}  ·  {', '.join(sizes)}  ·  {changes}")
