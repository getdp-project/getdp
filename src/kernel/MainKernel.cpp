// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <vector>
#include <string>
#include <string.h>
#include "GetDPConfig.h"
#include "GetDPVersion.h"
#include "onelab.h"
#include "ProData.h"
#include "ProParser.h"
#include "SolvingAnalyse.h"
#include "Pos_Format.h"
#include "LinAlg.h"
#include "OS.h"
#include "MallocUtils.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh.h>
#include <gmsh/GmshGlobal.h>
#include <gmsh/GmshVersion.h>
#include <gmsh/GmshConfig.h>
#include <gmsh/PView.h>
#endif


static void Info(int level, char *arg0)
{
  switch(level) {
  case 0:
    fprintf(
      stderr,
      "GetDP, a General environment for the treatment of Discrete Problems\n"
      "Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege\n"
      "Usage: %s [file] [options]\n"
      "Processing options:\n"
      "  -pre 'Resolution'         pre-processing\n"
      "  -cal                      processing\n"
      "  -pos 'PostOperation(s)'   post-processing\n"
      "  -msh file                 read mesh (in msh format) from file\n"
      "  -msh_scaling value        scale the input mesh by the given value\n"
      "  -gmshread file(s)         read gmsh data (same as GmshRead in "
      "resolution)\n"
      "  -gmshtag tag(s)           tag(s) associated to GmshRead data\n"
      "  -restart                  resume processing from where it stopped\n"
      "  -solve 'Resolution'       same as -pre 'Resolution' -cal\n"
      "  -split                    save processing results in separate files\n"
      "  -res file(s)              load processing results from file(s)\n"
      "  -name string              use string as generic file name\n"
      "  -adapt file               read adaptation constraints from file\n"
      "  -order num                restrict maximum interpolation order\n"
      "  -cache                    cache network computations to disk\n"
#if defined(HAVE_PETSC)
      "  -all-dofs                 define all the Dofs on all the ranks, instead "
      "of those of the mesh partition of each rank\n"
      "  -ras                      custom restricted additive Schwarz "
      "preconditioner, on a mesh partitioned with overlap (implies -all-dofs)\n"
      "  -ras_multiplicity         same, with a partition of unity by "
      "multiplicity\n"
      "  -ras_identity             same, without partition of unity "
      "(additive Schwarz)\n"
      "  -ras_oras alpha           optimized RAS, with Robin conditions of "
      "parameter alpha on the interfaces of the subdomains\n"
      "  -ras_coarse               add a coarse space (Nicolaides) to RAS\n"
      "  -ras_no_reuse             set up RAS again at each solve\n"
#endif
      "Linear solver options:\n"
#if defined(HAVE_PETSC)
      "  -solver file              specify parameter file (default: .petscrc)\n"
      "  [PETsc options]           PETSc options (must be listed after [file])\n"
#endif
#if defined(HAVE_SLEPC) && defined(HAVE_ARPACK)
      "  -arpack                   use Arpack instead of SLEPc as eigensolver\n"
#endif
#if defined(HAVE_SPARSKIT)
      "  -solver file              specify parameter file (default: "
      "solver.par)\n"
      "  -'Parameter' num          override value of solver parameter "
      "'Parameter'\n"
#endif
      "Output options:\n"
      "  -bin                      create binary output files\n"
      "  -list-based               create list-based Gmsh output files, "
      "instead of mesh-based ones when possible\n"
      "Other options:\n"
      "  -check                    interactive check of problem structure\n"
      "  -v num                    set verbosity level (default: 5)\n"
      "  -cpu                      report CPU times for all operations\n"
      "  -p num                    set progress indicator update (default: "
      "10)\n"
      "  -onelab name [address]    communicate with ONELAB (file or server "
      "address)\n"
      "  -setnumber name value     set constant number name=value (or -sn)\n"
      "  -setstring name value     set constant string name=value (or -ss)\n"
      "  -version                  show version number\n"
      "  -info                     show detailed version information\n"
      "  -help                     show this message\n",
      arg0);
    break;
  case 1: fprintf(stderr, "%s\n", GETDP_VERSION); break;
  case 2:
    fprintf(stderr, "Version          : %s\n", GETDP_VERSION);
    fprintf(stderr, "License          : %s\n", GETDP_SHORT_LICENSE);
    fprintf(stderr, "Build OS         : %s\n", GETDP_OS);
    fprintf(stderr, "Build date       : %s\n", GETDP_DATE);
    fprintf(stderr, "Build host       : %s\n", GETDP_HOST);
    fprintf(stderr, "Build options    :%s\n", GETDP_CONFIG_OPTIONS);
#if defined(HAVE_PETSC)
    fprintf(stderr, "PETSc version    : %d.%d.%d (%s arithmetic)\n",
            PETSC_VERSION_MAJOR, PETSC_VERSION_MINOR, PETSC_VERSION_SUBMINOR,
#if defined(PETSC_USE_COMPLEX)
            "complex"
#else
            "real"
#endif
    );
#endif
#if defined(HAVE_GMSH)
    fprintf(stderr, "Gmsh lib version : %s%s (%s)\n", GMSH_VERSION,
            GMSH_EXTRA_VERSION, GMSH_DATE);
    fprintf(stderr, "Gmsh lib options :%s\n", GMSH_CONFIG_OPTIONS);
#endif
    fprintf(stderr, "Packaged by      : %s\n", GETDP_PACKAGER);
    fprintf(stderr, "Web site         : http://getdp.info\n");
    fprintf(
      stderr,
      "Issue tracker    : https://gitlab.onelab.info/getdp/getdp/issues\n");
    break;
  }
  Message::Exit(0);
}

static void Get_Options(int argc, char *argv[], int *sargc, char **sargv,
                        char *pro, int *lres, int *lpos, int *check)
{
  strcpy(pro, "");

  int i = *sargc = 1;

  while(i < argc) {
    if(argv[i][0] == '-') {
      if(!strcmp(argv[i] + 1, "cal")) {
        Opt.Cal = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "check")) {
        *check = 1;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "xdata")) {
        Opt.XData = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "cache")) {
        Opt.NetworkCache = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "all-dofs")) {
        Opt.LocalDofs = false;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ras")) {
        Opt.RAS = RAS_BINARY;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ras_multiplicity")) {
        Opt.RAS = RAS_MULTIPLICITY;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ras_identity")) {
        Opt.RAS = RAS_IDENTITY;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ras_oras")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.ORAS = true;
          Opt.ORASAlpha = atof(argv[i]);
          i++;
        }
        else {
          Message::Error("Missing ORAS Robin coefficient alpha");
        }
      }
      else if(!strcmp(argv[i] + 1, "ras_coarse")) {
        Opt.RASCoarse = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ras_no_reuse")) {
        Opt.RASNoReuse = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "bin")) {
        Opt.Binary = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "list-based")) {
        Opt.GmshListBased = true;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "v2")) { // old name of the default
        Opt.GmshListBased = false;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "ascii")) {
        Opt.Binary = false;
        i++;
      }
      else if(!strcmp(argv[i] + 1, "split")) {
        Opt.Split = true;
        i++;
      }

      else if(!strcmp(argv[i] + 1, "socket")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Message::InitializeSocket(argv[i]);
          i++;
        }
        else {
          Message::Error("Missing socket name");
        }
      }

      else if(!strcmp(argv[i] + 1, "onelab")) {
        i++;
        if(i + 1 < argc && argv[i][0] != '-' && argv[i + 1][0] != '-') {
          Message::InitializeOnelab(argv[i], argv[i + 1]);
          i += 2;
        }
        else if(i < argc && argv[i][0] != '-') {
          Message::InitializeOnelab(argv[i], "");
          i += 1;
        }
        else {
          Message::Error("Missing client name and/or address of ONELAB server");
        }
      }

      else if(!strcmp(argv[i] + 1, "setnumber") || !strcmp(argv[i] + 1, "sn")) {
        i++;
        if(i + 1 < argc && argv[i][0] != '-') {
          CommandLineNumbers[argv[i]] =
            std::vector<double>(1, atof(argv[i + 1]));
          i += 2;
        }
        else {
          Message::Error("Missing name and/or value for number definition");
        }
      }

      else if(!strcmp(argv[i] + 1, "setstring") || !strcmp(argv[i] + 1, "ss")) {
        i++;
        if(i + 1 < argc && argv[i][0] != '-' && argv[i + 1][0] != '-') {
          CommandLineStrings[argv[i]] =
            std::vector<std::string>(1, argv[i + 1]);
          i += 2;
        }
        else {
          Message::Error("Missing name and/or value for string definition");
        }
      }

      else if(!strcmp(argv[i] + 1, "setlist") ||
              !strcmp(argv[i] + 1, "setlistofnumbers")) {
        i++;
        if(i + 1 < argc && argv[i][0] != '-') {
          std::string n(argv[i]);
          std::vector<double> v;
          int s = atoi(argv[i + 1]), j = 0;
          i += 2;
          while(j < s && i < argc) {
            v.push_back(atof(argv[i]));
            i++;
            j++;
          }
          if(j < s)
            Message::Error("Missing values in list (got %d instead of %d)", j,
                           s);
          CommandLineNumbers[n] = v;
        }
        else {
          Message::Error(
            "Missing name and/or value for definition of list of numbers");
        }
      }

      else if(!strcmp(argv[i] + 1, "restart")) {
        Opt.Cal = Opt.Restart = true;
        i++;
      }

      else if(!strcmp(argv[i] + 1, "verbose") || !strcmp(argv[i] + 1, "v")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Message::SetVerbosity(atoi(argv[i]));
          i++;
        }
        else {
          Message::Error("Missing number");
        }
      }

      else if(!strcmp(argv[i] + 1, "cpu")) {
        Message::SetInfoCpu(true);
        i++;
      }

      else if(!strcmp(argv[i] + 1, "help") || !strcmp(argv[i] + 1, "h") ||
              !strcmp(argv[i] + 1, "-help") || !strcmp(argv[i] + 1, "-h")) {
        Info(0, argv[0]);
      }

      else if(!strcmp(argv[i] + 1, "version") ||
              !strcmp(argv[i] + 1, "-version")) {
        Info(1, argv[0]);
      }

      else if(!strcmp(argv[i] + 1, "info") || !strcmp(argv[i] + 1, "-info")) {
        Info(2, argv[0]);
      }

      else if(!strcmp(argv[i] + 1, "progress") || !strcmp(argv[i] + 1, "p")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Message::SetProgressMeterStep(atoi(argv[i]));
          i++;
        }
        else {
          Message::Error("Missing number");
        }
      }

      else if(!strcmp(argv[i] + 1, "pre")) {
        i++;
        if(i < argc && argv[i][0] == '#') {
          Opt.Pre = true;
          *lres = -atoi(argv[i] + 1);
          i++;
        }
        else if(i < argc && argv[i][0] != '-') {
          Opt.Pre = true;
          Opt.Resolution = argv[i];
          i++;
        }
        else {
          Opt.Pre = true;
          *lres = 1;
        }
      }

      else if(!strcmp(argv[i] + 1, "order") || !strcmp(argv[i] + 1, "ord")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.Order = atof(argv[i]);
          i++;
        }
        else {
          Message::Error("Missing interpolation order");
        }
      }

      else if(!strcmp(argv[i] + 1, "solver")) {
        // fix when calling getdp from gmsh (since the GUI forces us
        // to put the -solver option before the .pro file!)
        sargv[(*sargc)++] = argv[i++];
        if(i < argc && argv[i][0] != '-') { sargv[(*sargc)++] = argv[i++]; }
        else {
          Message::Error("Missing solver option file name");
        }
      }

      else if(!strcmp(argv[i] + 1, "arpack")) {
        Opt.Arpack = true;
        i++;
      }

      else if(!strcmp(argv[i] + 1, "slepc")) { // (the default)
        Opt.Arpack = false;
        i++;
      }

      else if(!strcmp(argv[i] + 1, "solve") || !strcmp(argv[i] + 1, "sol")) {
        i++;
        if(i < argc && argv[i][0] == '#') {
          Opt.Pre = Opt.Cal = true;
          *lres = -atoi(argv[i] + 1);
          i++;
        }
        else if(i < argc && argv[i][0] != '-') {
          Opt.Pre = Opt.Cal = true;
          Opt.Resolution = argv[i];
          i++;
        }
        else {
          Opt.Pre = Opt.Cal = true;
          *lres = 1;
        }
      }

      else if(!strcmp(argv[i] + 1, "post") || !strcmp(argv[i] + 1, "pos")) {
        i++;
        Opt.Pos = true;
        if(i < argc && argv[i][0] == '#') {
          *lpos = -atoi(argv[i] + 1);
          i++;
        } // Only one numbered (#) PostOperation allowed
        else {
          std::vector<std::string> names;
          while(i < argc && argv[i][0] != '-') names.push_back(argv[i++]);
          if(names.empty())
            *lpos = 1;
          else
            Opt.PostOperations = names;
        }
      }

      else if(!strcmp(argv[i] + 1, "mesh") || !strcmp(argv[i] + 1, "msh") ||
              !strcmp(argv[i] + 1, "m")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.MshFile = argv[i];
          i++;
        }
        else {
          Message::Error("Missing file name");
        }
      }

      else if(!strcmp(argv[i] + 1, "msh_scaling")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.MshScaling = atof(argv[i]);
          i++;
        }
        else {
          Message::Error("Missing scaling value");
        }
      }

      else if(!strcmp(argv[i] + 1, "adapt") || !strcmp(argv[i] + 1, "adap") ||
              !strcmp(argv[i] + 1, "ada")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.AdaptFile = argv[i];
          i++;
        }
        else {
          Message::Error("Missing file name");
        }
      }

      else if(!strcmp(argv[i] + 1, "res")) {
        i++;
        std::vector<std::string> names;
        while(i < argc && argv[i][0] != '-') names.push_back(argv[i++]);
        if(names.empty())
          Message::Error("Missing file name");
        else
          Opt.ResFiles = names;
      }

      else if(!strcmp(argv[i] + 1, "gmshread")) {
        Opt.GmshReadTags.clear();
        i++;
        std::vector<std::string> names;
        while(i < argc && argv[i][0] != '-') names.push_back(argv[i++]);
        if(names.empty())
          Message::Error("Missing file name");
        else
          Opt.GmshReadFiles = names;
      }

      else if(!strcmp(argv[i] + 1, "gmshtag")) {
        Opt.GmshReadTags.clear();
        i++;
        while(i < argc && argv[i][0] != '-')
          Opt.GmshReadTags.push_back(atoi(argv[i++]));
        if(Opt.GmshReadTags.empty()) Message::Error("Missing tag");
      }

      else if(!strcmp(argv[i] + 1, "name")) {
        i++;
        if(i < argc && argv[i][0] != '-') {
          Opt.Name = argv[i];
          i++;
        }
        else {
          Message::Error("Missing string");
        }
      }

      else if(!strcmp(argv[i] + 1, "petscinfo") ||
              !strcmp(argv[i] + 1, "-petscinfo")) {
        sargv[(*sargc)++] = (char *)"-info";
        i++;
      }

      else {
        sargv[(*sargc)++] = argv[i++];
      }
    }
    else {
      if(!strlen(pro)) {
        sargv[0] = argv[i];
        strcpy(pro, argv[i++]);
      }
      else {
        sargv[(*sargc)++] = argv[i++];
      }
    }
  }

  // RAS needs all the Dofs: the overlap reaches Dofs of other partitions
  if(Opt.RAS) Opt.LocalDofs = false;

  if(Opt.ORAS && !Opt.RAS)
    Message::Error("-ras_oras requires -ras/-ras_multiplicity/-ras_identity");

  if(Opt.RASCoarse && !Opt.RAS)
    Message::Error("-ras_coarse requires -ras/-ras_multiplicity/-ras_identity");

  if(Opt.RASNoReuse && !Opt.RAS)
    Message::Error("-ras_no_reuse requires -ras/-ras_multiplicity/"
                   "-ras_identity");

  // on a single rank the subdomain is the whole domain: the system is solved
  // as without RAS (the overlap of the mesh is then not read)
  if(Opt.RAS && Message::GetCommSize() == 1) {
    Message::Info("RAS needs several ranks: solving without it");
    Opt.RAS = 0;
    Opt.ORAS = Opt.RASCoarse = Opt.RASNoReuse = false;
  }

  if(!strlen(pro)) {
    Message::Error("Missing input file name");
    Opt.Name = "";
    *sargc = 0;
  }
  else {
    if(Opt.Name.empty()) {
      Opt.Name = pro;
      // a name can be shorter than the extension
      size_t n = strlen(pro);
      if(n < 4 || (strcmp(pro + n - 4, ".pro") && strcmp(pro + n - 4, ".PRO")))
        strcat(pro, ".pro");
      else
        Opt.Name.resize(n - 4);
    }
    else {
      Opt.Name = Fix_RelativePath(Opt.Name.c_str(), pro);
      if(strcmp(pro + (strlen(pro) - 4), ".pro") &&
         strcmp(pro + (strlen(pro) - 4), ".PRO"))
        strcat(pro, ".pro");
    }

    std::string::size_type sep = Opt.Name.find_last_of("/\\");
    Opt.Path = (sep == std::string::npos) ? "" : Opt.Name.substr(0, sep + 1);
  }
}

#if defined(HAVE_GMSH)
class GmshMsg : public GmshMessage {
public:
  void operator()(std::string level, std::string msg)
  {
    if(level == "Fatal")
      Message::Fatal("%s", msg.c_str());
    else if(level == "Error")
      Message::Error("%s", msg.c_str());
    else if(level == "Warning")
      Message::Warning("%s", msg.c_str());
    else if(level == "Progress") {
    }
    else
      Message::Info("%s", msg.c_str());
  }
};
#endif

// Resets the shared state at the end of a run, so that the next run in the
// same process starts afresh: the options (Opt), the state of the Print and
// of its view (View), and with the problem structure the state of the run
// (Run), the evaluation context (Current) and the messages given once (see
// Init_ProblemStructure)
static void Free_GlobalVariables()
{
  bool server = Opt.CalledWithOnelabServer;
  Opt = Options();
  Opt.CalledWithOnelabServer = server;
  View = ViewState();
  Free_ProblemStructure();
  Free_ParserVariables();
}

void getdpPrintNumbers()
{
  for(std::map<std::string, std::vector<double> >::iterator it =
        GetDPNumbers.begin();
      it != GetDPNumbers.end(); it++) {
    printf("%s() = {", it->first.c_str());
    for(unsigned int i = 0; i < it->second.size(); i++) {
      if(i) printf(", ");
      printf("%g", it->second[i]);
    }
    printf("};\n");
  }
}

void getdpPrintStrings()
{
  for(std::map<std::string, std::vector<std::string> >::iterator it =
        GetDPStrings.begin();
      it != GetDPStrings.end(); it++) {
    printf("%s() = {", it->first.c_str());
    for(unsigned int i = 0; i < it->second.size(); i++) {
      if(i) printf(", ");
      printf("%s", it->second[i].c_str());
    }
    printf("};\n");
  }
}

void getdpClearNumbers() { GetDPNumbers.clear(); }

void getdpSetNumber(const std::string &name, double value)
{
  GetDPNumbers[name] = std::vector<double>(1, value);
  CommandLineNumbers[name] = std::vector<double>(1, value);
}

void getdpSetNumber(const std::string &name, const std::vector<double> &value)
{
  GetDPNumbers[name] = value;
  CommandLineNumbers[name] = value;
}

std::vector<double> &getdpGetNumber(const std::string &name)
{
  return GetDPNumbers[name];
}

void getdpClearStrings() { GetDPStrings.clear(); }

void getdpSetString(const std::string &name, const std::string &value)
{
  GetDPStrings[name] = std::vector<std::string>(1, value);
  CommandLineStrings[name] = std::vector<std::string>(1, value);
}

void getdpSetString(const std::string &name,
                    const std::vector<std::string> &value)
{
  GetDPStrings[name] = value;
  CommandLineStrings[name] = value;
}

std::vector<std::string> &getdpGetString(const std::string &name)
{
  return GetDPStrings[name];
}

int MainKernel(int argc, char *argv[])
{
  if(argc < 2) Info(0, argv[0]);

  std::string cmdline("");
  for(int i = 0; i < argc; i++) {
    if(i) cmdline += " ";
    cmdline += argv[i];
  }

  Message::Initialize(argc, argv);

  char pro[256];
  char **sargv = (char **)Malloc(256 * sizeof(char *));
  int sargc, lres = 0, lpos = 0, check = 0;
  Get_Options(argc, argv, &sargc, sargv, pro, &lres, &lpos, &check);

  if(Message::GetErrorCount()) {
    Message::Finalize();
    return Message::GetErrorCount();
  }
  Message::Info("Running '%s' [GetDP %s, %d node%s]", cmdline.c_str(),
                GETDP_VERSION, Message::GetCommSize(),
                Message::GetCommSize() > 1 ? "s" : "");
  Message::Cpu(3, true, true, true, true, true, "Started");

  if(sargc > 1) {
    std::string solveropt("");
    for(int i = 1; i < sargc; i++) {
      if(i > 1) solveropt += " ";
      solveropt += sargv[i];
    }
    Message::Debug("Passing unused options to solver: '%s'", solveropt.c_str());
  }

  if(Opt.ResFiles.empty()) Opt.ResFiles.push_back(Opt.Name + ".res");

  if(Opt.MshFile.empty()) {
    Opt.MshFile = Message::GetOnelabString("Gmsh/MshFileName");
    if(Opt.MshFile.size())
      Message::Info("Got mesh name from Onelab: '%s'", Opt.MshFile.c_str());
  }
  if(Opt.MshFile.empty()) Opt.MshFile = Opt.Name + ".msh";

#if defined(HAVE_GMSH)
  GmshMsg *msg = 0;
  if(!Opt.CalledWithOnelabServer) {
    // when called within the program that runs the ONELAB server (the mobile
    // and web apps), Gmsh is initialized already, with the program's options
    // and message handler
    Message::Info("Initializing Gmsh");
    // the configuration files of the user's Gmsh (gmshrc, gmsh-options) are not
    // read: they can set options unknown to the Gmsh library of GetDP (#97)
    gmsh::initialize(0, nullptr, false);
    gmsh::option::setNumber("General.Terminal", 0);
    if(!GmshGetMessageHandler()) {
      msg = new GmshMsg;
      GmshSetMessageHandler(msg);
    }
  }
  for(std::size_t j = 0; j < Opt.GmshReadFiles.size(); j++) {
    const char *name = Opt.GmshReadFiles[j].c_str();
    if(j < Opt.GmshReadTags.size() && Opt.GmshReadTags[j] >= 0) {
      PView::setGlobalTag(Opt.GmshReadTags[j]);
      Message::Info("GmshRead[%s] -> View[%d]", name, Opt.GmshReadTags[j]);
    }
    else {
      Message::Info("GmshRead[%s]", name);
    }
    GmshMergePostProcessingFile(name);
  }
#endif

  IncreaseStackSize();
  LinAlg_InitializeSolver(&sargc, &sargv);

  Init_ProblemStructure();
  Read_ProblemPreamble();
  Read_ProblemStructure(pro);
  Finalize_ProblemStructure();

  int choose = 1;
  if(!Opt.Pre && !Opt.Cal && !Opt.Pos && !check) {
    lres = lpos = 1;
    choose = 0;
  }

  if(lres) Print_ListResolution(choose, lres, Opt.Resolution);

  if(lpos) Print_ListPostOperation(choose, lpos, Opt.PostOperations);

  if(check) { Print_ProblemStructure(); }
  else {
    check =
      Message::GetOnelabNumber(Message::GetOnelabClientName() + "/}ModelCheck");
    if(check) Print_Object(check - 1);
  }

  if(Opt.Pre || Opt.Cal || Opt.Pos) SolvingAnalyse();

  // PETSc cannot be finalized if it will be re-initialized again in the same
  // process - so just don't finalize it if we use getdp as a library with a
  // provided onelab server (e.g. for the mobile apps)
  if(!Opt.CalledWithOnelabServer) LinAlg_FinalizeSolver();

  Message::PrintErrorCounter("Run");
  Message::Cpu(3, true, true, true, true, true, "Stopped");

  if(Message::GetVerbosity() == 99) { // debug
    getdpPrintNumbers();
    getdpPrintStrings();
  }

#if defined(HAVE_GMSH)
  if(!Opt.CalledWithOnelabServer) GmshFinalize();
  if(msg) delete msg;
#endif

  Free_GlobalVariables();
  Free(sargv);
  Message::Finalize(!Opt.CalledWithOnelabServer);
  return Message::GetErrorCount();
}

int getdp(const std::vector<std::string> &args, void *ptr)
{
  onelab::server *onelabServer = (onelab::server *)ptr;
  if(onelabServer != NULL) {
    onelab::server::setInstance(onelabServer);
    Opt.CalledWithOnelabServer = true;
    Message::SetExitOnError(2); // throw exception on error
  }
  int argc = args.size();
  std::vector<char *> argv(argc + 1, (char *)0);
  for(int i = 0; i < argc; i++) argv[i] = (char *)args[i].c_str();
  if(!Opt.CalledWithOnelabServer) return MainKernel(argc, &argv[0]);
  // errors throw within the program that runs the ONELAB server: free what
  // the run left, so that the next run starts afresh
  try {
    return MainKernel(argc, &argv[0]);
  } catch(...) {
    int errors = Message::GetErrorCount() ? Message::GetErrorCount() : 1;
    Free_GlobalVariables();
    Message::Finalize(!Opt.CalledWithOnelabServer);
    return errors;
  }
}
