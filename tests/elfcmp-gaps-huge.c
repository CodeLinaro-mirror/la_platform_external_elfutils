/* Build a minimal ET_REL ELF with a very large number of SHF_ALLOC
   sections, to exercise the region list that elfcmp --gaps=match builds.
   Copyright (C) 2026 Mohammed Mustafa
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
#include <endian.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* An unfixed elfcmp used to alloca a region for each of these sections.
   e_shnum is 16 bits wide, so this has to stay below 65535.  */
#define NSECS 60000

int
main (int argc, char **argv)
{
  if (argc != 2)
    {
      fprintf (stderr, "usage: %s output.elf\n", argv[0]);
      return 2;
    }

  static const char shstrtab[] = "\0.shstrtab\0.text";
  const size_t shstr_off = sizeof (Elf64_Ehdr);
  const size_t shdr_off = (shstr_off + sizeof shstrtab + 7) & ~(size_t) 7;
  const size_t shnum = NSECS + 2;	/* null section, .shstrtab, NSECS.  */
  const size_t total = shdr_off + shnum * sizeof (Elf64_Shdr);

  unsigned char *buf = calloc (1, total);
  if (buf == NULL)
    return 2;

  Elf64_Ehdr *ehdr = (Elf64_Ehdr *) buf;
  memcpy (ehdr->e_ident, ELFMAG, SELFMAG);
  ehdr->e_ident[EI_CLASS] = ELFCLASS64;
  ehdr->e_ident[EI_DATA] = (__BYTE_ORDER == __LITTLE_ENDIAN
			    ? ELFDATA2LSB : ELFDATA2MSB);
  ehdr->e_ident[EI_VERSION] = EV_CURRENT;
  ehdr->e_type = ET_REL;
  ehdr->e_machine = EM_X86_64;
  ehdr->e_version = EV_CURRENT;
  ehdr->e_shoff = shdr_off;
  ehdr->e_ehsize = sizeof (Elf64_Ehdr);
  ehdr->e_shentsize = sizeof (Elf64_Shdr);
  ehdr->e_shnum = shnum;
  ehdr->e_shstrndx = 1;

  memcpy (buf + shstr_off, shstrtab, sizeof shstrtab);

  Elf64_Shdr *shdr = (Elf64_Shdr *) (buf + shdr_off);
  shdr[1].sh_name = 1;
  shdr[1].sh_type = SHT_STRTAB;
  shdr[1].sh_offset = shstr_off;
  shdr[1].sh_size = sizeof shstrtab;
  shdr[1].sh_addralign = 1;
  for (size_t i = 2; i < shnum; i++)
    {
      shdr[i].sh_name = 11;
      shdr[i].sh_type = SHT_PROGBITS;
      shdr[i].sh_flags = SHF_ALLOC;
      shdr[i].sh_offset = shdr_off;
      shdr[i].sh_addralign = 1;
    }

  FILE *f = fopen (argv[1], "wb");
  if (f == NULL || fwrite (buf, 1, total, f) != total || fclose (f) != 0)
    {
      perror (argv[1]);
      return 2;
    }
  free (buf);
  return 0;
}
