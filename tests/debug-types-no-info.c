/* Test .debug_types and .debug_tu_index handling without .debug_info.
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
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <dwarf.h>
#include ELFUTILS_HEADER(dw)

static int
add_progbits (Elf *elf, uint32_t sh_name, const void *buf, size_t size)
{
  Elf_Scn *scn = elf_newscn (elf);
  if (scn == NULL)
    return -1;
  Elf_Data *data = elf_newdata (scn);
  if (data == NULL)
    return -1;
  data->d_buf = (void *) buf;
  data->d_type = ELF_T_BYTE;
  data->d_size = size;
  data->d_align = 1;
  Elf64_Shdr *shdr = elf64_getshdr (scn);
  if (shdr == NULL)
    return -1;
  shdr->sh_name = sh_name;
  shdr->sh_type = SHT_PROGBITS;
  return 0;
}

static int
write_types_elf (const char *path, bool with_tu_index)
{
  /* Section name table:
     1:   .shstrtab
     11:  .debug_line
     23:  .debug_abbrev
     37:  .debug_types
     50:  .debug_line.dwo
     66:  .debug_abbrev.dwo
     84:  .debug_types.dwo
     101: .debug_tu_index  */
  static const char shstrtab[] =
    "\0.shstrtab\0.debug_line\0.debug_abbrev\0.debug_types\0"
    ".debug_line.dwo\0.debug_abbrev.dwo\0.debug_types.dwo\0.debug_tu_index\0";

  /* Minimal non-empty .debug_line so dwarf_begin() accepts the ELF
     even though .debug_info is absent.  */
  static const unsigned char debug_line[] = { 0 };

  /* Minimal abbreviation table: code 1 = DW_TAG_type_unit, no children.  */
  static const unsigned char debug_abbrev[] = {
    1, DW_TAG_type_unit, DW_CHILDREN_no, 0, 0
  };

  /* Minimal DWARF 4 type unit (24 bytes total; DIE at offset 23).  */
  static const unsigned char debug_types[] = {
    20, 0, 0, 0,                /* unit_length = 20 */
    4, 0,                       /* version = 4 */
    0, 0, 0, 0,                 /* debug_abbrev_offset = 0 */
    8,                          /* address_size = 8 */
    8, 7, 6, 5, 4, 3, 2, 1,     /* type_signature = 0x0102030405060708 */
    23, 0, 0, 0,                /* type_offset = 23 */
    1,                          /* abbrev code 1 (DW_TAG_type_unit) */
  };

  /* Valid GNU DebugFission v2 .debug_tu_index containing DW_SECT_INFO (1),
     DW_SECT_TYPES (2), and DW_SECT_ABBREV (3) columns for 1 type unit.  */
  static const unsigned char debug_tu_index[] = {
    2, 0, 0, 0,                 /* version = 2 */
    3, 0, 0, 0,                 /* section_count = 3 */
    1, 0, 0, 0,                 /* unit_count = 1 */
    2, 0, 0, 0,                 /* slot_count = 2 */
    /* Hash table (2 * 8 bytes): slot 0 holds type_signature.  */
    8, 7, 6, 5, 4, 3, 2, 1,
    0, 0, 0, 0, 0, 0, 0, 0,
    /* Indices (2 * 4 bytes): slot 0 -> row 1.  */
    1, 0, 0, 0,
    0, 0, 0, 0,
    /* Section IDs: DW_SECT_INFO, DW_SECT_TYPES, DW_SECT_ABBREV.  */
    1, 0, 0, 0,
    2, 0, 0, 0,
    3, 0, 0, 0,
    /* Section offsets (row 1): 0, 0, 0.  */
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
    /* Section sizes (row 1): 0, 24, 5.  */
    0, 0, 0, 0,
    24, 0, 0, 0,
    5, 0, 0, 0,
  };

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

  if (with_tu_index)
    {
      if (add_progbits (elf, 50, debug_line, sizeof (debug_line)) != 0
	  || add_progbits (elf, 66, debug_abbrev, sizeof (debug_abbrev)) != 0
	  || add_progbits (elf, 84, debug_types, sizeof (debug_types)) != 0
	  || add_progbits (elf, 101, debug_tu_index,
			   sizeof (debug_tu_index)) != 0)
	goto fail;
    }
  else
    {
      if (add_progbits (elf, 11, debug_line, sizeof (debug_line)) != 0
	  || add_progbits (elf, 23, debug_abbrev, sizeof (debug_abbrev)) != 0
	  || add_progbits (elf, 37, debug_types, sizeof (debug_types)) != 0)
	goto fail;
    }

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

static int
check_types_elf (const char *path, bool with_tu_index)
{
  int fd = open (path, O_RDONLY);
  if (fd < 0)
    {
      perror (path);
      return 1;
    }

  Dwarf *dbg = dwarf_begin (fd, DWARF_C_READ);
  if (dbg == NULL)
    {
      fprintf (stderr, "dwarf_begin(%s): %s\n", path, dwarf_errmsg (-1));
      close (fd);
      return 1;
    }

  Dwarf_Die die;
  if (dwarf_offdie_types (dbg, 23, &die) == NULL)
    {
      fprintf (stderr, "dwarf_offdie_types(%s): %s\n", path, dwarf_errmsg (-1));
      dwarf_end (dbg);
      close (fd);
      return 1;
    }

  if (dwarf_tag (&die) != DW_TAG_type_unit)
    {
      fprintf (stderr, "unexpected tag 0x%x in %s\n", dwarf_tag (&die), path);
      dwarf_end (dbg);
      close (fd);
      return 1;
    }

  if (with_tu_index)
    {
      Dwarf_Off off = 0, sz = 0;
      if (dwarf_cu_dwp_section_info (die.cu, DW_SECT_TYPES, &off, &sz) != 0
	  || off != 0 || sz != 24)
	{
	  fprintf (stderr, "unexpected DW_SECT_TYPES info: off=%llu sz=%llu\n",
		   (unsigned long long) off, (unsigned long long) sz);
	  dwarf_end (dbg);
	  close (fd);
	  return 1;
	}
    }

  Dwarf_Die addr_die;
  if (dwarf_die_addr_die (dbg, die.addr, &addr_die) == NULL
      || addr_die.addr != die.addr
      || addr_die.cu != die.cu)
    {
      fprintf (stderr, "dwarf_die_addr_die(%s) failed\n", path);
      dwarf_end (dbg);
      close (fd);
      return 1;
    }

  dwarf_end (dbg);
  close (fd);
  return 0;
}

int
main (int argc, char **argv)
{
  if (argc != 3)
    {
      fprintf (stderr, "usage: %s {dwp|plain} FILE\n", argv[0]);
      return 2;
    }

  bool with_tu_index;
  if (strcmp (argv[1], "dwp") == 0)
    with_tu_index = true;
  else if (strcmp (argv[1], "plain") == 0)
    with_tu_index = false;
  else
    {
      fprintf (stderr, "unknown mode: %s\n", argv[1]);
      return 2;
    }

  elf_version (EV_CURRENT);

  if (write_types_elf (argv[2], with_tu_index) != 0)
    return 2;

  return check_types_elf (argv[2], with_tu_index);
}
