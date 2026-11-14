//
// AAD_A1 --- step 2 test program: print the SHA1 of files, like sha1sum
//
// compile: cc -march=native -Wall -Wextra -Wshadow -Werror -O3 sha1_file.c -o sha1_file
// usage:   ./sha1_file FILE...        (then compare with: sha1sum FILE...)
//

#include <stdio.h>
#include <stdlib.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_file_core.h"

int main(int argc,char **argv)
{
  file_buf_t f;
  u32_t hash[5];
  char hex[41];
  int status = 0;

  if(argc < 2)
  {
    fprintf(stderr,"usage: %s FILE...\n",argv[0]);
    return 1;
  }
  for(int a = 1;a < argc;a++)
  {
    if(load_file(argv[a],&f) != 0)
    {
      status = 1;
      continue;
    }
    sha1_buffer(f.data,f.size,hash);
    sha1_to_hex(hash,hex);
    printf("%s  %s\n",hex,argv[a]); // same format as sha1sum
    free(f.data);
  }
  return status;
}
