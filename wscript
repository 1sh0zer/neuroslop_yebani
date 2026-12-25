#! /usr/bin/env python
# encoding: utf-8
# klaymen1n

from __future__ import print_function
from waflib import Logs, Context, Configure
import os
import sys

VERSION = '1.0'
APPNAME = 'wormhead'
top = '.'

Context.Context.line_just = 55

projects=['third_party/cxxopts','third_party/rmlui','code/engine/math','code/engine/ids','code/engine/filesystem','code/engine/sim','code/engine/assets','code/engine/renderer/base','code/engine/renderer/backend-cpu','code/engine/renderer/backend-gpu','code/engine/renderer/match-view','code/engine/audio','code/engine/protocol','code/engine/match-setup','code/engine/controls','code/engine/match-engine','code/engine/highlights','code/app/utils','code/app/windows','code/app/network','code/app/wormnet','code/app/sdl','code/app/steam','code/app/ui','code/app/menu','code/app/sound','code/app/rmlui','code/app/game','code/app/gpu','code/app/core']

@Configure.conf
def check_pkg(conf, package, uselib_store, fragment, *k, **kw):
	errormsg = '{0} not available! Install {0} development package. Also you may need to set PKG_CONFIG_PATH environment variable'.format(package)
	confmsg = 'Checking for \'{0}\' sanity'.format(package)
	errormsg2 = '{0} isn\'t installed correctly. Make sure you installed proper development package for target architecture'.format(package)

	try:
		conf.check_cfg(package=package, args='--cflags --libs', uselib_store=uselib_store, *k, **kw )
	except conf.errors.ConfigurationError:
		conf.fatal(errormsg)

	try:
		conf.check_cxx(fragment=fragment, use=uselib_store, msg=confmsg, *k, **kw)
	except conf.errors.ConfigurationError:
		conf.fatal(errormsg2)

@Configure.conf
def get_taskgen_count(self):
	try: idx = self.tg_idx_count
	except: idx = 0 # don't set tg_idx_count to not increase counter
	return idx


def options(opt):
	grp = opt.add_option_group('Common options')
	
	grp.add_option('--disable-warns', action = 'store_true', dest = 'DISABLE_WARNS', default = False,
		help = 'disable warinigs while building [default: %default]')

	grp.add_option('-4', '--32bits', action = 'store_true', dest = 'TARGET32', default = False,
		help = 'allow targetting 32-bit engine(Linux/Windows/OSX x86 only) [default: %default]')

	grp.add_option('-D', '--debug-engine', action = 'store_true', dest = 'DEBUG_ENGINE', default = False,
		help = 'build with -DDEBUG [default: %default]')
	
	grp.add_option('--sanitize', action = 'store', dest = 'SANITIZE', default = '',
		help = 'build with sanitizers [default: %default]')
	
	opt.load('subproject compiler_optimizations whversion')

	opt.add_subproject(projects)

	opt.load('xcompile compiler_cxx compiler_c clang_compilation_database waf_unit_test subproject strip_on_install')
	if sys.platform == 'win32':
		opt.load('msvc msdev msvs')
	opt.load('reconfigure')

def check_deps(conf):

	if conf.env.DEST_OS != 'android':
		if conf.env.DEST_OS != 'win32':
			# Prefer system SDL3 (project uses SDL3). Fall back to SDL2 pkg name only if needed.
			if not conf.check_cfg(package='sdl3', uselib_store='SDL3', args=['--cflags', '--libs'], mandatory=False):
				conf.check_cfg(package='sdl2', uselib_store='SDL3', args=['--cflags', '--libs'])
			# SDL_image: pkg-config name varies across distros.
			if not conf.check_cfg(package='sdl3-image', uselib_store='SDL3_IMAGE', args=['--cflags', '--libs'], mandatory=False):
				if not conf.check_cfg(package='SDL3_image', uselib_store='SDL3_IMAGE', args=['--cflags', '--libs'], mandatory=False):
					conf.check_cfg(package='SDL2_image', uselib_store='SDL3_IMAGE', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='freetype2', uselib_store='FREETYPE2', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='zlib', uselib_store='ZLIB', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='spdlog', uselib_store='SPDLOG', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='openal', uselib_store='OPENAL', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='libmpg123', uselib_store='MPG123', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='sndfile', uselib_store='SNDFILE', args=['--cflags', '--libs'], mandatory=False)
			conf.check_cfg(package='RmlUi', args='--cflags --libs', uselib_store='RMLUI', mandatory=False)
	else:
		conf.check(lib='SDL3', uselib_store='SDL3', mandatory=False)
		conf.check(lib='SDL3_image', uselib_store='SDL3_IMAGE', mandatory=False)
		conf.check(lib='openal', uselib_store='OPENAL', mandatory=False)
		conf.check(lib='freetype', uselib_store='FREETYPE2', mandatory=False)
		conf.check(lib='z', uselib_store='ZLIB', mandatory=False)
		conf.check(lib='log', uselib_store='LOG', mandatory=False)


def configure(conf):
	if not conf.options.BUILD_TYPE:
		conf.options.BUILD_TYPE = 'debug'
	
	conf.load('subproject xcompile compiler_c compiler_cxx gccdeps gitversion whversion clang_compilation_database waf_unit_test enforce_pic strip_on_install')
	conf.load('fwgslib reconfigure compiler_optimizations')
	conf.env.BIT32_MANDATORY = conf.options.TARGET32
	if conf.env.BIT32_MANDATORY:
		Logs.info('WARNING: will build engine for 32-bit target')
		conf.load('force_32bit')

	if conf.options.DEBUG_ENGINE:
		conf.env.append_unique('DEFINES', [
			'DEBUG'
		])
		
	if conf.env.DEST_OS == 'android':
		conf.env.append_unique('DEFINES', [
			'ANDROID=1', '_ANDROID=1',
			'LINUX=1', '_LINUX=1',
			'POSIX=1', '_POSIX=1',
			'GNUC',
			'NO_HOOK_MALLOC',
			'_DLL_EXT=.so',
			'AL_LIBTYPE_STATIC'
		])

	if conf.options.DISABLE_WARNS:
		compiler_optional_flags = ['-w']
	else:
		compiler_optional_flags = [
			'-Wall',
			'-fdiagnostics-color=always',
			'-Wcast-align',
			'-Wuninitialized',
			'-Winit-self',
			'-Wstrict-aliasing',
			'-Wno-reorder',
			'-Wno-unknown-pragmas',
			'-Wno-unused-function',
			'-Wno-unused-but-set-variable',
			'-Wno-unused-value',
			'-Wno-unused-variable',
			'-Wno-unused-command-line-argument',
			'-faligned-new',
		]

	c_compiler_optional_flags = [
		'-fnonconst-initializers' # owcc
	]

	cflags, linkflags = conf.get_optimization_flags()


	flags = []
	
	if conf.options.SANITIZE:
		flags += ['-fsanitize=%s'%conf.options.SANITIZE]
	
	if conf.env.DEST_OS == 'android':
		flags += [
			'-I'+os.path.abspath('.')+'/third_party/SDL/include',
			'-I'+os.path.abspath('.')+'/third_party/SDL_image/include',
			'-I'+os.path.abspath('.')+'/third_party/openal-soft/include/',
			'-I'+os.path.abspath('.')+'/third_party/spdlog/include',
			'-I'+os.path.abspath('.')+'/third_party/toml++',
		]
		# liblog is a link library, not a compiler flag: compile-only flag
		# checks fail on clang when -llog reaches them with -Werror.
		linkflags += ['-llog']
	
	flags += ['-pipe', '-fPIC']
	flags += ['-pthread']
	flags += ['-funwind-tables', '-g']
	# -L is for the linker only; clang rejects it in compile-only checks.
	linkflags += ['-L'+os.path.abspath('.')+'/libs/'+conf.env.DEST_CPU+'/']
	
	cflags += flags
	linkflags += flags

	cxxflags = list(cflags)
	cxxflags += ['-std=c++23','-fpermissive']

	if conf.env.COMPILER_CC == 'gcc':
		conf.define('COMPILER_GCC', 1)
		
	conf.check_cc(cflags=cflags, linkflags=linkflags, msg='Checking for required C flags')
	conf.check_cxx(cxxflags=cxxflags, linkflags=linkflags, msg='Checking for required C++ flags')
	
	conf.env.append_unique('CFLAGS', cflags)
	conf.env.append_unique('CXXFLAGS', cxxflags)
	conf.env.append_unique('LINKFLAGS', linkflags)

	cxxflags += conf.filter_cxxflags(compiler_optional_flags, cflags)
	cflags += conf.filter_cflags(compiler_optional_flags + c_compiler_optional_flags, cflags)

	conf.env.append_unique('CFLAGS', cflags)
	conf.env.append_unique('CXXFLAGS', cxxflags)
	conf.env.append_unique('LINKFLAGS', linkflags)

	if conf.env.DEST_OS == 'android':
		conf.env.PREFIX = conf.env.PREFIX.replace('/lib', '') #fuck this
		conf.env.LIBDIR = conf.env.BINDIR = conf.env.PREFIX
	

	check_deps( conf )
	conf.add_subproject(projects)

def build(bld):
	if bld.env.DEST_OS == 'android':
		sdl_path = os.path.join('lib', bld.env.DEST_OS, bld.env.DEST_CPU, 'libSDL2.so')
		bld.install_files(bld.env.LIBDIR, [sdl_path])
	bld.add_subproject(projects)
