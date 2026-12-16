/* Test malformed .debug_line header_length bounds in libdw and readelf.
   This file is part of elfutils.

   This file is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.

   elfutils is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.  */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <elf.h>
#include <fcntl.h>
#include <gelf.h>
#include <libelf.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <dwarf.h>
#include ELFUTILS_HEADER(dw)

static int
write_debug_line_elf (const char *path, const unsigned char *line_data,
		      size_t line_size)
{
  static const char shstrtab[] = "\0.shstrtab\0.debug_line\0";

  int fd = open (path, O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0)
    {
      perror (path);
      return -1;
    }

  Elf *elf = elf_begin (fd, ELF_C_WRITE, NULL);
  if (elf == NULL)
    {
      fprintf (stderr, "elf_begin: %s\n", elf_errmsg (-1));
      close (fd);
      return -1;
    }

  Elf64_Ehdr *ehdr = elf64_newehdr (elf);
  if (ehdr == NULL)
    goto fail;
  ehdr->e_ident[EI_DATA] = ELFDATA2LSB;
  ehdr->e_type = ET_REL;
  ehdr->e_machine = EM_X86_64;
  ehdr->e_version = EV_CURRENT;
  ehdr->e_shstrndx = 1;

  Elf_Scn *scn = elf_newscn (elf);
  if (scn == NULL)
    goto fail;
  Elf_Data *data = elf_newdata (scn);
  if (data == NULL)
    goto fail;
  data->d_buf = (void *) shstrtab;
  data->d_type = ELF_T_BYTE;
  data->d_size = sizeof (shstrtab) - 1;
  data->d_align = 1;
  Elf64_Shdr *shdr = elf64_getshdr (scn);
  if (shdr == NULL)
    goto fail;
  shdr->sh_name = 1;
  shdr->sh_type = SHT_STRTAB;

  scn = elf_newscn (elf);
  if (scn == NULL)
    goto fail;
  data = elf_newdata (scn);
  if (data == NULL)
    goto fail;
  data->d_buf = (void *) line_data;
  data->d_type = ELF_T_BYTE;
  data->d_size = line_size;
  data->d_align = 1;
  shdr = elf64_getshdr (scn);
  if (shdr == NULL)
    goto fail;
  shdr->sh_name = 11;
  shdr->sh_type = SHT_PROGBITS;

  if (elf_compress (scn, ELFCOMPRESS_ZLIB, ELF_CHF_FORCE) < 0)
    goto fail;

  if (elf_update (elf, ELF_C_WRITE) < 0)
    goto fail;

  elf_end (elf);
  close (fd);
  return 0;

fail:
  fprintf (stderr, "libelf error: %s\n", elf_errmsg (-1));
  elf_end (elf);
  close (fd);
  return -1;
}

int
main (int argc, char **argv)
{
  if (argc != 3)
    {
      fprintf (stderr, "usage: %s short-hdr.elf cubin-oob.elf\n", argv[0]);
      return 2;
    }

  elf_version (EV_CURRENT);

  /* Case 1: DWARF 5 .debug_line whose header_length (0) is shorter than
     the fixed header fields that follow it (6 bytes).  read_line_header()
     must reject this so read_srcfiles() never computes linep > lineendp.  */
  static const unsigned char short_hdr_line[] = {
    14, 0, 0, 0,    /* unit_length = 14 */
    5, 0,           /* version = 5 */
    8,              /* address_size = 8 */
    0,              /* segment_selector_size = 0 */
    0, 0, 0, 0,     /* header_length = 0 (invalid: shorter than header) */
    1,              /* minimum_instruction_length */
    1,              /* maximum_operations_per_instruction */
    1,              /* default_is_stmt */
    0,              /* line_base */
    1,              /* line_range */
    1,              /* opcode_base (0 standard opcode lengths) */
  };

  /* Case 2: DWARF 5 .debug_line whose header_length (14) extends 4 bytes
     past the end of the unit/section (10 bytes after header_start).
     readelf's CUBIN offset check must not read 4 bytes past lineendp.  */
  static const unsigned char cubin_oob_line[] = {
    18, 0, 0, 0,    /* unit_length = 18 */
    5, 0,           /* version = 5 */
    8,              /* address_size = 8 */
    0,              /* segment_selector_size = 0 */
    14, 0, 0, 0,    /* header_length = 14 (4 bytes past lineendp) */
    1,              /* minimum_instruction_length */
    1,              /* maximum_operations_per_instruction */
    1,              /* default_is_stmt */
    0,              /* line_base */
    1,              /* line_range */
    1,              /* opcode_base */
    0, 0,           /* directory_entry_format_count = 0, directories_count = 0 */
    0, 0,           /* file_name_format_count = 0, file_name_count = 0 */
  };

  if (write_debug_line_elf (argv[1], short_hdr_line,
			    sizeof (short_hdr_line)) != 0
      || write_debug_line_elf (argv[2], cubin_oob_line,
			       sizeof (cubin_oob_line)) != 0)
    return 2;

  /* Verify libdw rejects both malformed .debug_line units cleanly.  */
  for (int i = 1; i <= 2; ++i)
    {
      int fd = open (argv[i], O_RDONLY);
      if (fd < 0)
	{
	  perror (argv[i]);
	  return 2;
	}
      Dwarf *dbg = dwarf_begin (fd, DWARF_C_READ);
      if (dbg == NULL)
	{
	  fprintf (stderr, "dwarf_begin(%s): %s\n", argv[i], dwarf_errmsg (-1));
	  close (fd);
	  return 2;
	}

      Dwarf_Off next_off = 0;
      Dwarf_CU *cu = NULL;
      Dwarf_Files *files = NULL;
      size_t nfiles = 0;
      Dwarf_Lines *lines = NULL;
      size_t nlines = 0;
      int res = dwarf_next_lines (dbg, 0, &next_off, &cu,
				  &files, &nfiles, &lines, &nlines);
      if (res != -1)
	{
	  fprintf (stderr, "expected dwarf_next_lines(%s) to fail, got %d\n",
		   argv[i], res);
	  dwarf_end (dbg);
	  close (fd);
	  return 1;
	}

      dwarf_end (dbg);
      close (fd);
    }

  return 0;
}
