#! /usr/bin/env python
# encoding: utf-8
# SPDX-License-Identifier: GPL-3.0-or-later
"""WORMHEAD's build version: the waf counterpart of cmake/Version.cmake.

The number is read when configuring (from --wh-version or the greatest
release tag), the commit is read when building, so a build made after a new
commit names that commit. The generated source is written before waf builds
its task graph, and only when its contents change, like CMake's configure_file.
"""

import re
import subprocess

RELEASE = re.compile(r'v((?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*))')
ARCHIVED = re.compile(r'^' + RELEASE.pattern + r'(?:-[0-9]+-g[0-9a-f]+)?$')
PLAIN = re.compile(r'[0-9]+\.[0-9]+\.[0-9]+')
TEMPLATE = 'code/app/core/src/build_version.cc.in'
ARCHIVE_VERSION = 'cmake/archive-version.txt'


def options(opt):
	opt.add_option('--wh-version', dest='WH_VERSION', default='',
		help='WORMHEAD version, MAJOR.MINOR.PATCH; empty reads the release tags [default: %default]')


def _read_version(conf):
	override = getattr(conf.options, 'WH_VERSION', '')
	if override:
		if not PLAIN.fullmatch(override):
			conf.fatal('--wh-version is "%s", not MAJOR.MINOR.PATCH' % override)
		return override

	# A source archive already has its version filled in by git archive; do
	# not ask git, which may belong to an unrelated repository.
	archived = conf.path.find_node(ARCHIVE_VERSION)
	if archived:
		text = archived.read(encoding='utf-8').strip()
		if not text.startswith('$Format:'):
			match = ARCHIVED.fullmatch(text)
			return match.group(1) if match else '0.0.0'

	git = conf.env.GIT and conf.env.GIT[0]
	if not git:
		return '0.0.0'

	try:
		tags = subprocess.check_output(
			[git, 'tag', '--merged', 'HEAD', '--list', 'v*'],
			cwd=conf.path.abspath(), stderr=subprocess.DEVNULL, text=True)
	except (OSError, subprocess.CalledProcessError):
		return '0.0.0'

	best = (0, 0, 0)
	for tag in tags.splitlines():
		match = RELEASE.fullmatch(tag.strip())
		if match:
			parts = tuple(int(part) for part in match.group(1).split('.'))
			if parts > best:
				best = parts
	return '.'.join(str(part) for part in best)


def configure(conf):
	if not conf.env.GIT:
		conf.find_program('git', mandatory=False)
	conf.env.WH_VERSION = _read_version(conf)
	conf.env.WH_SOURCE_DIR = conf.path.abspath()
	conf.msg('WORMHEAD version', conf.env.WH_VERSION)


def _git(env, args):
	git = env.GIT and env.GIT[0]
	if not git:
		return ''
	try:
		return subprocess.check_output(
			[git] + args, cwd=env.WH_SOURCE_DIR,
			stderr=subprocess.DEVNULL, text=True).strip()
	except (OSError, subprocess.CalledProcessError):
		return ''


def generate(bld, target='build_version.cc', template=TEMPLATE):
	"""Write the generated source before waf creates its tasks, and return its node."""
	source = bld.path.find_node(template) or bld.srcnode.find_node(template)
	if not source:
		bld.fatal('Cannot find build_version template: %s' % template)

	commit = _git(bld.env, ['rev-parse', '--short=12', 'HEAD'])
	if commit and _git(bld.env, ['--no-optional-locks', 'status', '--porcelain', '--untracked-files=no']):
		commit += '-modified'

	text = source.read(encoding='utf-8')
	text = text.replace('@VERSION@', bld.env.WH_VERSION).replace('@commit@', commit)

	output = bld.path.get_bld().find_or_declare(target)
	output.parent.mkdir()
	if not output.exists() or output.read(encoding='utf-8') != text:
		output.write(text, encoding='utf-8')
	return output
