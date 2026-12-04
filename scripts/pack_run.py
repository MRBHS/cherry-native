"""297 S5: the packer's runner for every tool (PackNative.packRun): sys.argv = [this, <tool path>, <tool args>...]. The :pack process keeps one Python for its life and
runs tools of two trees, repo/ (Switch 2) and repo/s1/ (Switch 1, Peanuts Native 0.1.11), whose modules share names (nso, patch_nso, shader_split, ...): the modules
loaded from the repository by an earlier tool are dropped first, so each tool imports its own tree's. Then the tool runs as __main__, its folder first on sys.path."""
import os, runpy, sys

def main():
    tool = os.path.abspath(sys.argv[1])
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for name, mod in list(sys.modules.items()):
        f = getattr(mod, '__file__', None) or ''
        if f and os.path.abspath(f).startswith(repo + os.sep): del sys.modules[name]
    sys.path[:] = [p for p in sys.path if not os.path.abspath(p or '.').startswith(repo + os.sep)]   # (an earlier tool's folders of either tree)
    sys.path.insert(0, os.path.dirname(tool))
    sys.argv = sys.argv[1:]
    runpy.run_path(tool, run_name='__main__')

main()