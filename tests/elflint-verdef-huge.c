/* Build a minimal ET_DYN ELF with a .gnu.version_d section holding a very
   large number of version definitions, to exercise check_verdef in elflint.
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

/* Each Verdef plus its single Verdaux takes 28 bytes of the file, but an
   unfixed elflint used to alloca 16 bytes of stack for each of them.  */
#define NDEFS 100000

int
main (int argc, char **argv)
{
  if (argc != 2)
    {
      fprintf (stderr, "usage: %s output.elf\n", argv[0]);
      return 2;
    }

  static const char shstrtab[] = "\0.shstrtab\0.dynstr\0.gnu.version_d";
  static const char dynstr[] = "\0a";
  const size_t shstr_off = sizeof (Elf64_Ehdr);
  const size_t dynstr_off = shstr_off + sizeof shstrtab;
  const size_t verdef_off = (dynstr_off + sizeof dynstr + 3) & ~(size_t) 3;
  const size_t entsize = sizeof (Elf64_Verdef) + sizeof (Elf64_Verdaux);
  const size_t verdef_size = NDEFS * entsize;
  const size_t shdr_off = (verdef_off + verdef_size + 7) & ~(size_t) 7;
  const size_t total = shdr_off + 4 * sizeof (Elf64_Shdr);

  unsigned char *buf = calloc (1, total);
  if (buf == NULL)
    return 2;

  Elf64_Ehdr *ehdr = (Elf64_Ehdr *) buf;
  memcpy (ehdr->e_ident, ELFMAG, SELFMAG);
  ehdr->e_ident[EI_CLASS] = ELFCLASS64;
  ehdr->e_ident[EI_DATA] = (__BYTE_ORDER == __LITTLE_ENDIAN
			    ? ELFDATA2LSB : ELFDATA2MSB);
  ehdr->e_ident[EI_VERSION] = EV_CURRENT;
  ehdr->e_type = ET_DYN;
  ehdr->e_machine = EM_X86_64;
  ehdr->e_version = EV_CURRENT;
  ehdr->e_shoff = shdr_off;
  ehdr->e_ehsize = sizeof (Elf64_Ehdr);
  ehdr->e_shentsize = sizeof (Elf64_Shdr);
  ehdr->e_shnum = 4;
  ehdr->e_shstrndx = 1;

  memcpy (buf + shstr_off, shstrtab, sizeof shstrtab);
  memcpy (buf + dynstr_off, dynstr, sizeof dynstr);

  for (size_t i = 0; i < NDEFS; i++)
    {
      Elf64_Verdef *def = (Elf64_Verdef *) (buf + verdef_off + i * entsize);
      def->vd_version = EV_CURRENT;
      def->vd_cnt = 1;
      def->vd_ndx = i + 1;
      def->vd_aux = sizeof (Elf64_Verdef);
      def->vd_next = i + 1 < NDEFS ? entsize : 0;
      Elf64_Verdaux *aux = (Elf64_Verdaux *) (def + 1);
      aux->vda_name = 1;
    }

  Elf64_Shdr *shdr = (Elf64_Shdr *) (buf + shdr_off);
  shdr[1].sh_name = 1;
  shdr[1].sh_type = SHT_STRTAB;
  shdr[1].sh_offset = shstr_off;
  shdr[1].sh_size = sizeof shstrtab;
  shdr[1].sh_addralign = 1;
  shdr[2].sh_name = 11;
  shdr[2].sh_type = SHT_STRTAB;
  shdr[2].sh_offset = dynstr_off;
  shdr[2].sh_size = sizeof dynstr;
  shdr[2].sh_addralign = 1;
  shdr[3].sh_name = 19;
  shdr[3].sh_type = SHT_GNU_verdef;
  shdr[3].sh_flags = SHF_ALLOC;
  shdr[3].sh_offset = verdef_off;
  shdr[3].sh_size = verdef_size;
  shdr[3].sh_link = 2;
  shdr[3].sh_info = NDEFS;
  shdr[3].sh_addralign = 4;

  FILE *f = fopen (argv[1], "wb");
  if (f == NULL || fwrite (buf, 1, total, f) != total || fclose (f) != 0)
    {
      perror (argv[1]);
      return 2;
    }
  free (buf);
  return 0;
}
