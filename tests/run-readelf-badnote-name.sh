#! /bin/sh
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

tempfiles badnote-stap.elf badnote-pad-ga.elf badnote-long.elf

testrun ${abs_builddir}/readelf-badnote-name \
  badnote-stap.elf badnote-pad-ga.elf badnote-long.elf

# Unterminated 4-byte owner name "stap" right at the end of the note buffer
# must not read past the buffer in ebl_object_note_type_name/ebl_object_note.
testrun_compare ${abs_top_builddir}/src/readelf -n badnote-stap.elf <<\EOF

Note section [ 2] '.note.test' of 16 bytes at offset 0x58:
  Owner          Data size  Type
  stap                   0  <unknown>: 3
EOF

# Unterminated 1-byte owner name "G" followed by non-NUL alignment padding
# "A$\x06" must not be misread as a "GA" GNU Build Attribute note.
testrun_compare ${abs_top_builddir}/src/readelf -n badnote-pad-ga.elf <<\EOF

Note section [ 2] '.note.test' of 16 bytes at offset 0x58:
  Owner          Data size  Type
  G                      0  <unknown>: 256
EOF

# Long unterminated owner name (>= 64 bytes) exercises the heap copy path.
testrun_compare ${abs_top_builddir}/src/readelf -n badnote-long.elf <<\EOF

Note section [ 2] '.note.test' of 84 bytes at offset 0x58:
  Owner          Data size  Type
  stapsdtxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx          0  <unknown>: 3
EOF

exit 0
