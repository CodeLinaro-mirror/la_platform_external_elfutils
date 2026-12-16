/* Generate malformed SHT_NOTE ELF files with unterminated owner names.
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
#include <fcntl.h>
#include <gelf.h>
#include <libelf.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int
write_note_elf (const char *path, uint32_t namesz, uint32_t descsz,
		uint32_t type, const void *payload, size_t payload_size)
{
  static const char shstrtab[] = "\0.shstrtab\0.note.test\0";

  unsigned char buf[128];
  if (sizeof (GElf_Nhdr) + payload_size > sizeof (buf))
    return -1;

  GElf_Nhdr nhdr = {
    .n_namesz = namesz,
    .n_descsz = descsz,
    .n_type = type,
  };
  memcpy (buf, &nhdr, sizeof (nhdr));
  memcpy (buf + sizeof (nhdr), payload, payload_size);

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
  /* Use the opposite byte order from the host so libelf converts the
     SHT_NOTE section into an exact-sized heap allocation on read,
     exposing any read past the note buffer under ASan or Valgrind.  */
#if __BYTE_ORDER == __LITTLE_ENDIAN
  ehdr->e_ident[EI_DATA] = ELFDATA2MSB;
#else
  ehdr->e_ident[EI_DATA] = ELFDATA2LSB;
#endif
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
  data->d_buf = buf;
  data->d_type = ELF_T_NHDR;
  data->d_size = sizeof (nhdr) + payload_size;
  data->d_align = 4;
  shdr = elf64_getshdr (scn);
  if (shdr == NULL)
    goto fail;
  shdr->sh_name = 11;
  shdr->sh_type = SHT_NOTE;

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
  if (argc != 4)
    {
      fprintf (stderr, "usage: %s stap.elf pad-ga.elf long.elf\n", argv[0]);
      return 2;
    }

  elf_version (EV_CURRENT);

  /* Case 1: 16-byte SHT_NOTE with n_namesz = 4, n_descsz = 0, n_type = 3,
     and unterminated owner name "stap" ending right at the buffer end.  */
  static const unsigned char stap_payload[4] = { 's', 't', 'a', 'p' };

  /* Case 2: 16-byte SHT_NOTE with n_namesz = 1 ("G"), n_descsz = 0,
     n_type = NT_GNU_BUILD_ATTRIBUTE_OPEN (0x100), followed by non-NUL
     alignment padding "A$\x06".  startswith(name, "GA") must not read
     past n_namesz into the padding byte 'A'.  */
  static const unsigned char pad_ga_payload[4] = { 'G', 'A', '$', 0x06 };

  /* Case 3: 84-byte SHT_NOTE with n_namesz = 72 (exceeding stack buffer),
     n_descsz = 0, n_type = 3, unterminated name exercising heap path.  */
  unsigned char long_payload[72];
  memset (long_payload, 'x', sizeof (long_payload));
  memcpy (long_payload, "stapsdt", 7);

  if (write_note_elf (argv[1], 4, 0, 3,
		      stap_payload, sizeof (stap_payload)) != 0
      || write_note_elf (argv[2], 1, 0, 0x100 /* NT_GNU_BUILD_ATTRIBUTE_OPEN */,
			 pad_ga_payload, sizeof (pad_ga_payload)) != 0
      || write_note_elf (argv[3], 72, 0, 3,
			 long_payload, sizeof (long_payload)) != 0)
    return 1;

  return 0;
}
