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

# With --gaps=match, elfcmp used to alloca() one region for each
# SHF_ALLOC section, and then an array for all of them.  The section
# count comes from the untrusted ELF file, so a file with many sections
# could exhaust the process stack and crash elfcmp.  The generated file
# has 60000 such sections, which needs well over 1 MB of stack, so run
# elfcmp with a smaller stack limit.

tempfiles gaps-huge.elf

testrun ${abs_builddir}/elfcmp-gaps-huge gaps-huge.elf

# Skip the test if the stack limit cannot be lowered.
(ulimit -s 512) 2> /dev/null || exit 77

# Comparing the file with itself must succeed, and must not crash.
(ulimit -s 512; \
 testrun ${abs_top_builddir}/src/elfcmp --gaps=match gaps-huge.elf gaps-huge.elf)

exit 0
