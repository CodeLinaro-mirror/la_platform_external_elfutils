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

tempfiles debug-line-short-hdr.elf debug-line-cubin-oob.elf short.out short.err short.norm

# Verify libdw rejects short and over-long .debug_line header_length values
# without reading past the section buffer.
testrun ${abs_builddir}/debug-line-header-length \
  debug-line-short-hdr.elf debug-line-cubin-oob.elf

# Verify readelf --debug-dump=line handles a CUBIN-length header_length that
# extends past lineendp without reading 4 bytes out of bounds.
testrun_compare ${abs_top_builddir}/src/readelf --debug-dump=line \
  debug-line-cubin-oob.elf <<\EOF

DWARF section [ 2] '.debug_line' at offset 0x58:

Table at offset 0:

 Length:                         18
 DWARF version:                  5
 Prologue length:                14
 Address size:                   8
 Segment selector size:          0
 Min instruction length:         1
 Max operations per instruction: 1
 Initial value if 'is_stmt':     1
 Line base:                      0
 Line range:                     1
 Opcode base:                    1

Opcodes:

Directory table:
      []

File name table:
      []

No line number statements.
EOF

# Verify readelf --debug-dump=line rejects header_length = 0 cleanly without
# computing an underflowing pointer or crashing under sanitizers/valgrind.
status=0
testrun ${abs_top_builddir}/src/readelf --debug-dump=line \
  debug-line-short-hdr.elf > short.out 2> short.err || status=$?
test "$status" -eq 1
sed 's|^[^:]*:|readelf:|' short.err > short.norm
diff -u short.norm - <<\EOF
readelf: invalid data at offset 18 in section [2] '.debug_line'
EOF

exit 0
