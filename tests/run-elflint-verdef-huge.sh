#! /bin/sh
# Copyright (C) 2026 Mohammed Mustafa
# This file is part of elfutils.
#
# This file is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.
#
# elfutils is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

. $srcdir/test-subr.sh

# check_verdef in elflint used to alloca() one list node for every entry
# of a .gnu.version_d section.  The number of entries comes from the
# untrusted ELF file, so a large section could exhaust the process stack
# and crash elflint.  The generated file has 100000 entries, which needs
# about 1.6 MB of stack, so run elflint with a smaller stack limit.

tempfiles verdef-huge.elf verdef-huge.out

testrun ${abs_builddir}/elflint-verdef-huge verdef-huge.elf

# Skip the test if the stack limit cannot be lowered.
(ulimit -s 512) 2> /dev/null || exit 77

# The file is not valid (all entries use the same name), so elflint is
# expected to report errors and exit 1, but it must not crash.
status=0
(ulimit -s 512; testrun ${abs_top_builddir}/src/elflint --quiet verdef-huge.elf) \
  > verdef-huge.out 2>&1 || status=$?
test "$status" -eq 1
grep -q "duplicate version name" verdef-huge.out

exit 0
