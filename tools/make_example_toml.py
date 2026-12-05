# make_example_toml.py - writes dist/SWOSX.example.toml: every setting with its meaning.
# Input: tools/rexglue_settings.txt (scope, class, REX_SETTING arguments of the rexglue-sdk headers).
# Usage: python3 tools/make_example_toml.py tools/rexglue_settings.txt dist/SWOSX.example.toml scope.name=value ...
import re,sys
raw=[l.rstrip('\n').split('\t') for l in open(sys.argv[1])]
active=dict(a.split('=',1) for a in sys.argv[3:])  # 'scope.name=value  # comment'
# defaults the port sets in code (src/main.cpp), shown instead of the SDK's
port_default={'ui.title':"'SWOS 2007'",
 'hid.sdl.mappings_file':"'C:\\path\\to\\gamecontrollerdb.txt'"}
# player-facing notes replace the SDK's help text
note={
'title.game_root':"Folder with the game's files (default.xex, SWOS.xzp, data\\). Empty: Documents\\SWOSX\\assets,\n# imported from your copy of the game on the first start.",
'title.game_writable':"Mount the game's folder writable. The game never needs it.",
'title.update_root':"Title update files. SWOS has none.",
'kernel.license_mask':"1 = full game. 0 (ReXGlue's default) runs the trial, which locks CLASSIC graphics.",
'kernel.user_language':"Game language as XLanguage ID: 0 = follow Windows, 1 English, 2 Japanese, 3 German,\n# 4 French, 5 Spanish, 6 Italian.",
'kernel.user_country':"Console country code (103 = United States).",
'kernel.headless':"System dialogs (keyboard, message boxes) answer at once without showing.",
'kernel.command_line':"Arguments the game sees after default.xex.",
'hid.shared_pads':"true: every pad controls player 1. false: pad 1 = player 1, pad 2 = player 2 (two-player matches).",
'hid.mnk_mode':"Keyboard and mouse act as a pad.",
'ui.title':"Window title.",
'hid.sdl.mappings_file':"SDL mappings for pads SDL does not know. Default: gamecontrollerdb.txt next to this file,\n# written on the first start; add a line there for your pad (https://github.com/mdqinc/SDL_GameControllerDB).",
'ui.fullscreen':"true: borderless fullscreen on the whole monitor. false: a window of window_width x window_height.",
'ui.fullscreen_exclusive':"With fullscreen: exclusive fullscreen (switches the monitor's mode) instead of borderless.",
'ui.window_width':"Window width in pixels, 0 = the video mode width (ui.video_mode_width).",
'ui.window_height':"Window height in pixels, 0 = the video mode height.",
'ui.monitor':"Monitor to open on: 1 = the first, 2 = the second, ...; 0 or one not there = the main monitor. Kept here when the window moves to another monitor.",
'ui.aspect_ratio':"Window shape: stretch, 4:3, 5:4, 3:2, 16:10, 16:9, 21:9, 32:9.",
'ui.resolution':"Video mode the game sees as a preset or WxH (e.g. '1920x1080'); empty: ui.video_mode_*.",
'ui.cursor_timeout':"Seconds before an idle mouse cursor hides, 0 = never.",
'gpu.vsync':"Wait for the monitor's refresh. false can tear.",
'gpu.frame_limit':"Most frames shown per second, 0 = no limit (the game itself runs at 60).",
'gpu.resolution_scale_x':"Internal resolution scale 1..8 (2 = 2560x1440). Needs a fast GPU; keep x and y equal.",
'gpu.resolution_scale_y':"See resolution_scale_x.",
'gpu.driver':"Graphics API: any (= d3d12 on Windows), d3d12, vulkan.",
'gpu.anisotropic_override':"Texture filtering: -1 the game's choice, 0 off, 1..5 = 1x..16x.",
'gpu.xenos.swap_post_effect':"Edge smoothing of the final picture: none, fxaa, fxaa_extreme.",
'gpu.xenos.present_letterbox':"Keep the game's aspect ratio (black bars) instead of stretching to the window.",
'apu.mute':"No sound.",
'apu.mute_unfocused':"No sound while the window is in the background.",
'apu.gain':"Volume, 1 = normal, 0..4.",
'app.config_file':"Set by the port (Documents\\SWOSX\\SWOSX.toml); a value here has no effect.",
'app.user_root':"Set by the port to Documents\\SWOSX\\profile (the game's save container). Leave it.",
'app.log_root':"Set by the port to Documents\\SWOSX\\logs. Leave it.",
'app.root':"Folder of the program's own files (gamecontrollerdb.txt, metadata), empty = the exe's folder.",
'app.cache_root':"Shader cache folder; empty = no shader cache on disk.",
'app.name':None,
'swos.auto_save':"true: every match is also kept as replays\\YYYYMMDD-HHMMSS.XRP; LATEST.XRP is always written.",
}
player=['title','kernel','ui','gpu','gpu.xenos:swap_post_effect,present_letterbox','apu','hid','swos','app','log']
life={'kStartupOnly':'needs a restart','kUntilLaunch':'needs a restart','kRestart':'needs a restart'}
def fmt(typ,val):
    v=val.strip()
    if 'path' in typ or 'string' in typ:
        v=v.strip('"').replace('\\\\','\\')
        return "'"+v+"'"
    if v.startswith('!'): return 'true'
    if typ=='f64' and '.' not in v: v+='.0'
    return v
entries=[]
for sc,cls,body in raw:
    parts=[p.strip() for p in re.findall(r'\s*(?:"(?:[^"\\]|\\.)*"(?:\s*"(?:[^"\\]|\\.)*")*|Range\{[^}]*\}|Allowed\([^)]*\)|[^,]+)',body)]
    typ,name,default=parts[0],parts[1],parts[2]
    helptext=re.sub(r'"\s*"','',parts[3]).strip('"')
    traits=parts[4:]
    if sc=='clock/perf': sc='clock' if cls=='ClockSettings' else 'perf'
    full=sc+'.'+name
    extra=[]
    for t in traits:
        if t.startswith('Range'): extra.append('range '+t[6:-1].replace(', ','..'))
        if t.startswith('Allowed'): extra.append('one of '+', '.join(x.strip().strip('"') for x in t[8:-1].split(',')))
        if t in life: extra.append(life[t])
    entries.append(dict(scope=sc,name=name,full=full,typ=typ,default=fmt(typ,default),help=helptext,extra=extra))
entries.append(dict(scope='swos',name='auto_save',full='swos.auto_save',typ='bool',default='false',help='',extra=[]))
for n,d,h in [('fire', 'Control', 'Fire (in a match)'), ('bench', 'Shift', 'Call the bench (when the ball is out of play)'), ('highlight', 'Space', 'Save a highlight (in a replay)'), ('replay', 'R', 'Replay'), ('stats', 'S', 'Match statistics'), ('fire2', '', 'PC key Right Ctrl, LB in every scheme (what it does is not known yet)'), ('f2', '', 'PC key F2, right stick click (not known yet)'), ('pause', 'Escape', 'START: pause menu (everywhere)'), ('up', 'Up', 'D pad up (everywhere)'), ('down', 'Down', 'D pad down'), ('left', 'Left', 'D pad left'), ('right', 'Right', 'D pad right'), ('menu_select', 'Return, Control', 'Menus: A, choose'), ('menu_back', 'Backspace, Space', 'Menus: B, back'), ('menu_x', 'X', 'Menus: X'), ('menu_y', 'Y', 'Menus: Y')]:
    entries.append(dict(scope='swos.keys',name=n,full='swos.keys.'+n,typ='std::string',default="'"+d+"'",help=h,extra=[]))
out=[]
out.append('''# SWOSX.toml - every setting of the SWOS XBLA port, in Documents\\SWOSX.
#
# A line starting with # is off: the setting keeps its default, the value shown. To change one,
# remove the # in front of it and set the value. Strings and paths in '...', true/false, numbers.
# Any setting can also be given for one start only on the command line:
#   swos.exe --ui.fullscreen=false --ui.window_width=1280 --ui.window_height=720
# In the game: F11 or Alt+Enter = window <-> fullscreen (kept in this file), F4 = settings window, F3 = debug, F7 = achievements, ` (key left of 1) = console.
# NOTE: saving in the F4 window rewrites this file with only the changed values, without these
# comments.
''')
def block(sc,only=None,title=None):
    es=[e for e in entries if e['scope']==sc and (only is None or e['name'] in only)]
    if not es: return
    out.append(f'\n[{sc}]' + (f'  # {title}' if title else ''))
    for e in es:
        n=note.get(e['full'],e['help'])
        if n is None: continue
        ex=[x for x in e['extra'] if not (x.startswith('one of') and e['full'] in note)]
        c=n+('' if not ex else ' ('+'; '.join(ex)+')')
        out.append('# '+c)
        if e['full'] in active:
            out.append(e['name']+' = '+active[e['full']])
        else:
            out.append('# '+e['name']+' = '+port_default.get(e['full'],e['default']))
titles={'title':"the game's files",'kernel':'the console','ui':'window and display','gpu':'graphics',
 'apu':'sound','hid':'controllers, keyboard, mouse','hid.sdl':'controller mappings','swos':"the port's own",
 'app':'folders','log':'log files (Documents\\SWOSX\\logs)','ui.sdl':'','clock':'','perf':'profiling',
 'runtime':'emulated console memory and threads','gpu.xenos':'graphics emulation (Xbox 360 GPU)',
 'gpu.d3d12':'Direct3D 12 (gpu.driver = d3d12)','gpu.vulkan':'Vulkan (gpu.driver = vulkan)'}
for sc in ['title','kernel','ui','gpu']: block(sc,title=titles[sc])
block('gpu.xenos',only={'swap_post_effect','present_letterbox'},title='picture; then graphics emulation internals')
es=[e['name'] for e in entries if e['scope']=='gpu.xenos' and e['name'] not in ('swap_post_effect','present_letterbox')]
out.append('# -- the rest of [gpu.xenos]: graphics emulation internals, the defaults are right for SWOS --')
xen=len(out)
block('gpu.xenos',only=set(es))
del out[xen]  # (no second [gpu.xenos] header)
for sc in ['apu','hid','hid.sdl','swos']: block(sc,title=titles[sc])
out.append('''
# The keyboard. fire .. f2 act in a match and press whatever pad button the control scheme
# chosen on the game's CONTROLS screen has for that function, so they work in every scheme;
# menu_* act on the menu screens (A choose, B back). Keys separated by commas, by name: Control,
# Shift, Alt, Return, Space, Backspace, Escape, Tab, Up, Down, Left, Right, A..Z, 0..9, F1..F24,
# Numpad0..Numpad9, Insert, Delete, Home, End, PageUp, PageDown, ... ('' = no key). Changing one in
# the F4 window applies at once and is written into this file. (F11, F3, F4, F7 and ` are taken.)''')
block('swos.keys',title='keyboard')
for sc in ['app','log']: block(sc,title=titles[sc])
out.append('''
# ---------------------------------------------------------------------------------------------
# Below: emulation internals and developer switches. The defaults are right for SWOS; change
# them only to track down a problem.
# ---------------------------------------------------------------------------------------------''')
for sc in ['ui.sdl','clock','perf','runtime']: block(sc,title=titles[sc] or None)
for sc in ['gpu.d3d12','gpu.vulkan']: block(sc,title=titles[sc])
open(sys.argv[2],'w',newline='\r\n').write('\n'.join(out)+'\n')
