/* Relative paths in a model included from another directory, run from the
   parent directory of its main file. The test copies this file as
   relative_paths/main.pro, relative_paths_model.pro as
   relative_paths/inc/model.pro and relative_paths_table.tab as
   relative_paths/inc/table.tab (see CMakeLists.txt), and runs

     getdp relative_paths/main.pro -msh parallel.msh -solve Poisson -pos Map

   The files that inc/model.pro writes (CreateDir, Print, Printf, at the top
   level and in its resolution and post-operation) are relative to this main
   file, as is MainDirectory, while the files that it reads (ReadTable, the
   list function and the operation) are relative to inc/, as is
   CurrentDirectory there. */

Include "inc/model.pro";
