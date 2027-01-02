project(
	'luminus',
	'c',
	version: '1.3.1',
	license: 'Apache-2.0',
	license_files: 'LICENSE',
	meson_version: '>=1.3',
	default_options: ['c_std=c11', 'warning_level=2', 'werror=true', 'buildtype=debugoptimized', 'b_pie=true'],
)

add_project_arguments(
	'-D_POSIX_C_SOURCE=200809L',
	'-DWLR_USE_UNSTABLE',
	'-Wno-unused-parameter',
	'-Wundef',
	'-Wshadow',
	'-Wstrict-prototypes',
	'-Wmissing-prototypes',
	language: 'c',
)

# A mistake that somebody could use ends the program instead: see package/hard.sh. The memory checkers do more than that.
compiler = meson.get_compiler('c')
guards = compiler.get_supported_arguments('-fstack-protector-strong', '-fstack-clash-protection')
add_project_arguments(guards, language: 'c')
if get_option('optimization') not in ['plain', '0', 'g'] and get_option('b_sanitize') in ['none', []]
	add_project_arguments('-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=3', language: 'c')
endif
add_project_link_arguments('-Wl,-z,relro', '-Wl,-z,now', language: 'c')

wayland_server = dependency('wayland-server', version: '>=1.24')
wayland_client = dependency('wayland-client', version: '>=1.24')
wlroots = dependency('wlroots-0.20', version: ['>=0.20.3', '<0.21'])
pixman = dependency('pixman-1')
open_gl = [dependency('egl'), dependency('gbm'), dependency('glesv2')]
xkbcommon = dependency('xkbcommon')
# Letters: the names of windows, and menus.
pango = dependency('pangocairo', include_type: 'system')
libinput = dependency('libinput', version: '>=1.28')
math = compiler.find_library('m')

scenefx = dependency('scenefx-0.5')
wayland_protocols = dependency('wayland-protocols', version: '>=1.47').get_variable('pkgdatadir')
scanner = find_program(dependency('wayland-scanner', native: true).get_variable('wayland_scanner'))

# Some headers of wlroots need these.
server_code = []
background_effect = wayland_protocols / 'staging/ext-background-effect/ext-background-effect-v1.xml'
# It lies beside this folder as long as Luminus is a part of the repository of the desktop Plumora.
protocol = import('fs').is_dir('protocol') ? 'protocol' : '../protocol'
shell = files(protocol / 'luminus-shell.xml')
trial = files(protocol / 'luminus-trial.xml')
power = files(protocol / 'wlr-output-power-management-unstable-v1.xml')
foreach file : [files(protocol / 'wlr-layer-shell-unstable-v1.xml'), power, background_effect, shell, trial]
	server_code += custom_target(
		input: file,
		output: '@BASENAME@-protocol.h',
		command: [scanner, 'server-header', '@INPUT@', '@OUTPUT@'],
	)
endforeach
foreach file : [background_effect, shell, trial]
	server_code += custom_target(
		input: file,
		output: '@BASENAME@-protocol.c',
		command: [scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
	)
endforeach

sources = files(
	'src/base/hear.c',
	'src/base/near.c',
	'src/base/run.c',
	'src/base/tap.c',
	'src/base/text.c',
	'src/base/words.c',
	'src/draw/background.c',
	'src/draw/canvas.c',
	'src/draw/card.c',
	'src/draw/copy.c',
	'src/draw/effects.c',
	'src/draw/letters.c',
	'src/draw/picture.c',
	'src/draw/renew.c',
	'src/draw/shape.c',
	'src/input/across.c',
	'src/input/below.c',
	'src/input/claim.c',
	'src/input/corner.c',
	'src/input/cursor.c',
	'src/input/device.c',
	'src/input/dwell.c',
	'src/input/follow.c',
	'src/input/gesture.c',
	'src/input/ghost.c',
	'src/input/grab.c',
	'src/input/hold.c',
	'src/input/keyboard.c',
	'src/input/method.c',
	'src/input/number.c',
	'src/input/pen.c',
	'src/input/point.c',
	'src/input/pointer.c',
	'src/input/press.c',
	'src/input/steady.c',
	'src/input/tablet.c',
	'src/input/touch.c',
	'src/input/wheel.c',
	'src/main.c',
	'src/motion/act.c',
	'src/motion/course.c',
	'src/motion/drive.c',
	'src/motion/events.c',
	'src/motion/keys.c',
	'src/motion/manner.c',
	'src/motion/motions.c',
	'src/motion/pose.c',
	'src/options.c',
	'src/programs/able.c',
	'src/programs/desktop.c',
	'src/programs/ease.c',
	'src/programs/frames.c',
	'src/programs/hints.c',
	'src/programs/idle.c',
	'src/programs/layer.c',
	'src/programs/list.c',
	'src/programs/lock.c',
	'src/programs/menu.c',
	'src/programs/popup.c',
	'src/programs/play.c',
	'src/programs/programs.c',
	'src/programs/state.c',
	'src/programs/talk.c',
	'src/programs/trial.c',
	'src/programs/trust.c',
	'src/programs/watch.c',
	'src/programs/wish.c',
	'src/programs/x11.c',
	'src/programs/x11tell.c',
	'src/programs/xdg.c',
	'src/screen/again.c',
	'src/screen/arrange.c',
	'src/screen/away.c',
	'src/screen/card.c',
	'src/screen/color.c',
	'src/screen/extra.c',
	'src/screen/label.c',
	'src/screen/lens.c',
	'src/screen/mode.c',
	'src/screen/meter.c',
	'src/screen/pace.c',
	'src/screen/power.c',
	'src/screen/screen.c',
	'src/screen/space.c',
	'src/screen/stage.c',
	'src/screen/wanted.c',
	'src/screen/zoom.c',
	'src/session.c',
	'src/settings/absence.c',
	'src/settings/action.c',
	'src/settings/asked.c',
	'src/settings/bounds.c',
	'src/settings/command.c',
	'src/settings/config.c',
	'src/settings/deed.c',
	'src/settings/items.c',
	'src/settings/files.c',
	'src/settings/gear.c',
	'src/settings/keys.c',
	'src/settings/layout.c',
	'src/settings/lines.c',
	'src/settings/moving.c',
	'src/settings/notice.c',
	'src/settings/length.c',
	'src/settings/own.c',
	'src/settings/region.c',
	'src/settings/rows.c',
	'src/settings/rule.c',
	'src/settings/settings.c',
	'src/settings/shortcut.c',
	'src/settings/start.c',
	'src/settings/table.c',
	'src/settings/which.c',
	'src/settings/trigger.c',
	'src/window/adjust.c',
	'src/window/aside.c',
	'src/window/attention.c',
	'src/window/begin.c',
	'src/window/board.c',
	'src/window/choice.c',
	'src/window/desk.c',
	'src/window/frame.c',
	'src/window/goal.c',
	'src/window/memory.c',
	'src/window/moves.c',
	'src/window/outline.c',
	'src/window/place.c',
	'src/window/plain.c',
	'src/window/pull.c',
	'src/window/rearrange.c',
	'src/window/roster.c',
	'src/window/slide.c',
	'src/window/snap.c',
	'src/window/strip.c',
	'src/window/tabs.c',
	'src/window/tile.c',
	'src/window/title.c',
	'src/window/window.c',
	'src/window/windows.c',
)

# What lets programs ask for the picture of a screen.
share = get_option('prefix') / get_option('datadir') / 'luminus'
# A desktop that starts Luminus itself keeps it to itself.
place = get_option('session') ? get_option('bindir') : get_option('libexecdir') / 'plumora'
if get_option('session')
	install_data('data/luminus.desktop', install_dir: get_option('datadir') / 'wayland-sessions')
	install_data('data/luminus-portals.conf', install_dir: get_option('datadir') / 'xdg-desktop-portal')
	install_data('data/share.sh', 'data/choose.sh', 'data/menu.sh', install_dir: share)
	# Where systemd is, it finds this. Where it is not, it is only a file.
	install_data('data/luminus-session.target', install_dir: get_option('prefix') / 'lib/systemd/user')
	configure_file(input: 'data/share.conf', output: 'share.conf', configuration: {'folder': share}, format: 'cmake@',
		install_dir: share)
	install_man('data/luminus.1', 'data/luminus.conf.5')
	pages = get_option('datadir') / 'doc/luminus'
	install_data('README.md', 'CHANGELOG.md', 'CONTRIBUTING.md', 'SECURITY.md', 'LICENSE', install_dir: pages)
	foreach folder : ['docs', 'examples']
		install_subdir(folder, install_dir: pages, install_mode: ['rw-r--r--', 'root', 'root'])
	endforeach
endif

# One draws with OpenGL and has blur, round corners and shadows. The plain one is for computers that cannot do that.
wms = {}
foreach name, effects : {'luminus': 1, 'luminus-plain': 0}
	wms += {
		name: executable(
			name,
			sources,
			server_code,
			include_directories: 'src',
			c_args: ['-DLUMINUS_EFFECTS=@0@'.format(effects), '-DLUMINUS_SHARE="@0@"'.format(share),
				'-DLUMINUS_VERSION="@0@"'.format(meson.project_version())],
			# SceneFX comes first: it takes the place of the scene in wlroots.
			dependencies: [effects == 1 ? [scenefx] : [], wlroots, wayland_server, pixman, open_gl, xkbcommon, libinput, pango, math],
			install: true,
			install_dir: place,
		),
	}
endforeach

# The tests bring their own program.
test_code = []
protocols = {
	'xdg-shell': wayland_protocols / 'stable/xdg-shell/xdg-shell.xml',
	'viewporter': wayland_protocols / 'stable/viewporter/viewporter.xml',
	'ext-background-effect-v1': background_effect,
	'luminus-shell': shell,
	'luminus-trial': trial,
	'ext-data-control-v1': wayland_protocols / 'staging/ext-data-control/ext-data-control-v1.xml',
	'ext-foreign-toplevel-list-v1': wayland_protocols / 'staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml',
	'ext-idle-notify-v1': wayland_protocols / 'staging/ext-idle-notify/ext-idle-notify-v1.xml',
	'ext-session-lock-v1': wayland_protocols / 'staging/ext-session-lock/ext-session-lock-v1.xml',
	'ext-workspace-v1': wayland_protocols / 'staging/ext-workspace/ext-workspace-v1.xml',
	'ext-image-capture-source-v1': wayland_protocols / 'staging/ext-image-capture-source/ext-image-capture-source-v1.xml',
	'ext-image-copy-capture-v1': wayland_protocols / 'staging/ext-image-copy-capture/ext-image-copy-capture-v1.xml',
	'pointer-constraints-unstable-v1': wayland_protocols / 'unstable/pointer-constraints/pointer-constraints-unstable-v1.xml',
	'pointer-gestures-unstable-v1': wayland_protocols / 'unstable/pointer-gestures/pointer-gestures-unstable-v1.xml',
	'security-context-v1': wayland_protocols / 'staging/security-context/security-context-v1.xml',
	'tearing-control-v1': wayland_protocols / 'staging/tearing-control/tearing-control-v1.xml',
	'xdg-activation-v1': wayland_protocols / 'staging/xdg-activation/xdg-activation-v1.xml',
	'xdg-dialog-v1': wayland_protocols / 'staging/xdg-dialog/xdg-dialog-v1.xml',
	'xdg-system-bell-v1': wayland_protocols / 'staging/xdg-system-bell/xdg-system-bell-v1.xml',
	'xdg-toplevel-tag-v1': wayland_protocols / 'staging/xdg-toplevel-tag/xdg-toplevel-tag-v1.xml',
	'xdg-decoration-unstable-v1': wayland_protocols / 'unstable/xdg-decoration/xdg-decoration-unstable-v1.xml',
	'idle-inhibit-unstable-v1': wayland_protocols / 'unstable/idle-inhibit/idle-inhibit-unstable-v1.xml',
	'input-method-unstable-v2': files(protocol / 'input-method-unstable-v2.xml'),
	'text-input-unstable-v3': wayland_protocols / 'unstable/text-input/text-input-unstable-v3.xml',
	'color-management-v1': wayland_protocols / 'staging/color-management/color-management-v1.xml',
	'cursor-shape-v1': wayland_protocols / 'staging/cursor-shape/cursor-shape-v1.xml',
	'relative-pointer-unstable-v1': wayland_protocols / 'unstable/relative-pointer/relative-pointer-unstable-v1.xml',
	'tablet-unstable-v2': wayland_protocols / 'unstable/tablet/tablet-unstable-v2.xml',
	'keyboard-shortcuts-inhibit-unstable-v1': wayland_protocols / 'unstable/keyboard-shortcuts-inhibit/keyboard-shortcuts-inhibit-unstable-v1.xml',
	'virtual-keyboard-unstable-v1': files(protocol / 'virtual-keyboard-unstable-v1.xml'),
	'wlr-foreign-toplevel-management-unstable-v1': files(protocol / 'wlr-foreign-toplevel-management-unstable-v1.xml'),
	'wlr-gamma-control-unstable-v1': files(protocol / 'wlr-gamma-control-unstable-v1.xml'),
	'wlr-layer-shell-unstable-v1': files(protocol / 'wlr-layer-shell-unstable-v1.xml'),
	'wlr-output-management-unstable-v1': files(protocol / 'wlr-output-management-unstable-v1.xml'),
	'wlr-output-power-management-unstable-v1': power,
	'wlr-screencopy-unstable-v1': files(protocol / 'wlr-screencopy-unstable-v1.xml'),
	'wlr-virtual-pointer-unstable-v1': files(protocol / 'wlr-virtual-pointer-unstable-v1.xml'),
}
foreach name, file : protocols
	test_code += [
		custom_target(
			input: file,
			output: name + '-client.h',
			command: [scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
		),
		custom_target(
			input: file,
			output: name + '.c',
			command: [scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
		),
	]
endforeach

# What only the test needs that knows all of them.
seldom = {
	'alpha-modifier-v1': wayland_protocols / 'staging/alpha-modifier/alpha-modifier-v1.xml',
	'fractional-scale-v1': wayland_protocols / 'staging/fractional-scale/fractional-scale-v1.xml',
	'linux-dmabuf-v1': wayland_protocols / 'stable/linux-dmabuf/linux-dmabuf-v1.xml',
	'presentation-time': wayland_protocols / 'stable/presentation-time/presentation-time.xml',
	'primary-selection-unstable-v1': wayland_protocols / 'unstable/primary-selection/primary-selection-unstable-v1.xml',
	'single-pixel-buffer-v1': wayland_protocols / 'staging/single-pixel-buffer/single-pixel-buffer-v1.xml',
	'xdg-foreign-unstable-v1': wayland_protocols / 'unstable/xdg-foreign/xdg-foreign-unstable-v1.xml',
	'xdg-foreign-unstable-v2': wayland_protocols / 'unstable/xdg-foreign/xdg-foreign-unstable-v2.xml',
	'xdg-output-unstable-v1': wayland_protocols / 'unstable/xdg-output/xdg-output-unstable-v1.xml',
	'wlr-data-control-unstable-v1': files(protocol / 'wlr-data-control-unstable-v1.xml'),
}
seldom_code = []
foreach name, file : seldom
	seldom_code += custom_target(
		input: file,
		output: name + '.c',
		command: [scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
	)
endforeach

# Without a graphics card, and with one where there is one: that of the module vgem is enough.
card = import('fs').exists('/dev/dri/renderD128')
# There is no mouse here that a real driver knows.
driver = shared_module(
	'driver',
	'tests/driver.c',
	c_args: ['-Wno-missing-prototypes'],
	dependencies: [libinput, wlroots.partial_dependency(compile_args: true, includes: true)],
	override_options: ['b_sanitize=none'],
)
leaks = {'LSAN_OPTIONS': 'suppressions=@0@:print_suppressions=0'.format(files('tests/leaks')[0].full_path())}
foreach name : ['adjust', 'arrow', 'aside', 'attention', 'away', 'board', 'choice', 'claim', 'colors', 'config', 'deeds', 'desktop', 'devices', 'drag', 'ease', 'effects', 'files', 'frames', 'glass', 'glide', 'goals', 'help', 'hints', 'hold', 'idle', 'keep', 'keys', 'lock', 'long', 'looks', 'may', 'memory', 'method', 'motions', 'named', 'nested', 'odd', 'oddhand', 'paste', 'pen', 'plain', 'play', 'pull', 'random', 'region', 'renew', 'roll', 'room', 'rules', 'screens', 'session', 'setup', 'snap', 'sorts', 'spaces', 'spots', 'stage', 'swipes', 'tabs', 'talk', 'tile', 'titles', 'touch', 'triggers', 'trust', 'wanted', 'windows', 'words', 'x11', 'x11odd', 'xwayland']
	program = executable(
		'test-' + name,
		'tests' / name + '.c',
		'tests/camera.c',
		'tests/finger.c',
		'tests/holder.c',
		'tests/painter.c',
		'tests/program.c',
		'tests/told.c',
		test_code,
		name == 'random' ? [seldom_code, 'tests/stranger.c'] : [],
		dependencies: [wayland_client, xkbcommon, math, dependency('xcb')],
	)
	# The memory checkers want to be loaded before everything else.
	before = name != 'devices' ? {} : {
		'LUMINUS_PRELOAD': driver.full_path(),
		'ASAN_OPTIONS': 'halt_on_error=1:abort_on_error=1:print_summary=1:verify_asan_link_order=0',
	}
	needs = name != 'devices' ? [] : [driver]
	# One that waits for much that moves does its parts at the same time.
	parts = {
		'ease': ['blur', 'auto', 'animations'],
		'motions': ['all', 'come', 'rise', 'rule', 'back', 'lock', 'levels', 'lines', 'save', 'still', 'crowd', 'screens', 'spaces'],
	}.get(name, [''])
	foreach part : parts
		if name not in ['colors', 'ease', 'effects']
			plain = {'WLR_RENDERER': 'pixman'} + leaks + before
			test(' '.join([name, part, 'plain']).replace('  ', ' '), program, args: [wms['luminus-plain']] + (part != '' ? [part] : []),
				env: plain, depends: needs, timeout: 60)
		endif
		if card
			software = {
				'WLR_RENDERER_ALLOW_SOFTWARE': '1',
				# The Mesa of Debian 13 refuses LIBGL_ALWAYS_SOFTWARE with a card.
				'MESA_LOADER_DRIVER_OVERRIDE': 'kms_swrast',
			} + leaks
			test(' '.join([name, part]).strip(), program, args: [wms['luminus']] + (part != '' ? [part] : []),
				env: software + before, depends: needs, timeout: 60)
		endif
	endforeach
	if name == 'x11'
		ahead = shared_module(
			'ahead',
			'tests/ahead.c',
			c_args: '-D_GNU_SOURCE',
			dependencies: dependency('xcb'),
			override_options: ['b_sanitize=none'],
		)
		early = {
			'WLR_RENDERER': 'pixman',
			'LUMINUS_PRELOAD': ahead.full_path(),
			# The memory checkers want to be loaded before everything else.
			'ASAN_OPTIONS': 'halt_on_error=1:abort_on_error=1:print_summary=1:verify_asan_link_order=0',
		}
		test('x11 ahead', program, args: wms['luminus-plain'], env: early + leaks, depends: ahead, timeout: 60)
	endif
endforeach

# The pages have to say what the program does.
test('documents', find_program('sh'), args: [files('tests/documents.sh'), wms['luminus-plain']], timeout: 120)
test('report', find_program('sh'), args: [files('tests/report.sh'), wms['luminus-plain']])
