/* Relative paths in a model included from another directory, run from the
   parent directory of this main file: the files that inc/model.pro writes
   (CreateDir, Print, Printf, at the top level and in its resolution and
   post-operation) are relative to this main file, as is MainDirectory, while
   the files that it reads (ReadTable, the list function and the operation)
   are relative to inc/, as is CurrentDirectory there.

   cd ..; getdp relative_paths/main.pro -msh parallel.msh -solve Poisson
     -pos Map */

Include "inc/model.pro";
