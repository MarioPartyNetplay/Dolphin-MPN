var wshShell		= new ActiveXObject("WScript.Shell")
var oFS				= new ActiveXObject("Scripting.FileSystemObject");

// Resolve paths from this script so MSBuild can invoke it from any working directory.
var scriptDir               = oFS.GetParentFolderName(WScript.ScriptFullName);
var mgbaDir                 = oFS.BuildPath(scriptDir, "mgba");
if (!oFS.FolderExists(mgbaDir))
{
	WScript.Echo("mGBA sources not found at " + mgbaDir + ". Run git submodule update --init --recursive");
	WScript.Quit(1);
}
wshShell.CurrentDirectory   = mgbaDir;
var outfile                 = "../version.c";
var cmd_commit              = " describe --always --abbrev=40 --dirty";
var cmd_commit_short        = " describe --always --dirty";
var cmd_branch              = " symbolic-ref --short HEAD";
var cmd_rev                 = " rev-list HEAD --count";
var cmd_tag                 = " describe --tag --exact-match";

function GetGitExe()
{
    var gitexe = wshShell.ExpandEnvironmentStrings("%ProgramFiles%") + "\\Git\\cmd\\git.exe";

    if (oFS.FileExists(gitexe))
        return '"' + gitexe + '"';

    gitexe = wshShell.ExpandEnvironmentStrings("%ProgramFiles(x86)%") + "\\Git\\cmd\\git.exe";

    if (oFS.FileExists(gitexe))
        return '"' + gitexe + '"';

    return "git";
}

function GetFirstStdOutLine(cmd)
{
	try
	{
		var exec = wshShell.Exec(cmd);
		// Git commands such as symbolic-ref and describe --exact-match fail on
		// detached submodule checkouts used by CI. Treat empty output as unknown.
		while (exec.Status == 0)
			WScript.Sleep(10);
		if (exec.StdOut.AtEndOfStream)
			return "";
		return exec.StdOut.ReadLine();
	}
	catch (e)
	{
		return "";
	}
}

function GetFileContents(f)
{
	try
	{
		return oFS.OpenTextFile(f).ReadAll();
	}
	catch (e)
	{
		// file doesn't exist
		return "";
	}
}

// get version from version.cmake
var version_cmake   = GetFileContents("version.cmake");
var version_major_match = version_cmake.match(/set\(LIB_VERSION_MAJOR (.*)\)/);
var version_minor_match = version_cmake.match(/set\(LIB_VERSION_MINOR (.*)\)/);
var version_patch_match = version_cmake.match(/set\(LIB_VERSION_PATCH (.*)\)/);
var version_abi_match   = version_cmake.match(/set\(LIB_VERSION_ABI (.*)\)/);
if (!version_major_match || !version_minor_match || !version_patch_match || !version_abi_match)
{
	WScript.Echo("Failed to parse version.cmake in " + wshShell.CurrentDirectory);
	WScript.Quit(1);
}
var version_major   = version_major_match[1];
var version_minor   = version_minor_match[1];
var version_patch   = version_patch_match[1];
var version_abi     = version_abi_match[1];
var version_string  = version_major + "." + version_minor + "." + version_patch;

// get info from git
var gitexe = GetGitExe();
var commit      	= GetFirstStdOutLine(gitexe + cmd_commit);
var commit_short    = GetFirstStdOutLine(gitexe + cmd_commit_short);
var branch  		= GetFirstStdOutLine(gitexe + cmd_branch);
var rev	        	= GetFirstStdOutLine(gitexe + cmd_rev);
var tag 	    	= GetFirstStdOutLine(gitexe + cmd_tag);
var binary_name     = "mgba";
var project_name    = "mGBA";

if (!rev)
    rev = -1;

if (tag)
{
	version_string = tag;
}
else if (branch)
{
	if (branch == "master")
		version_string = rev + "-" + commit_short;
	else
		version_string = branch + "-" + rev + "-" + commit_short;

	if (branch != version_abi)
        version_string = version_abi + "-" + version_string;
}

if (!commit)
	commit = "(unknown)";
if (!commit_short)
	commit_short = "(unknown)";
if (!branch)
	branch = "(unknown)";

var out_contents =
    "#include <mgba/core/version.h>\n" +
    "MGBA_EXPORT const char* const gitCommit = \"" + commit + "\";\n" +
    "MGBA_EXPORT const char* const gitCommitShort = \"" + commit_short + "\";\n" +
    "MGBA_EXPORT const char* const gitBranch = \"" + branch + "\";\n" +
    "MGBA_EXPORT const int gitRevision = " + rev + ";\n" +
    "MGBA_EXPORT const char* const binaryName = \"" + binary_name + "\";\n" +
    "MGBA_EXPORT const char* const projectName = \"" + project_name + "\";\n" +
    "MGBA_EXPORT const char* const projectVersion = \"" + version_string + "\";\n";

// check if file needs updating
if (out_contents == GetFileContents(outfile))
{
	WScript.Echo(project_name + ": " + outfile + " current at " + version_string);
}
else
{
	// needs updating - writeout current info
	oFS.CreateTextFile(outfile, true).Write(out_contents);
	WScript.Echo(project_name + ": " + outfile + " updated to " + version_string);
}