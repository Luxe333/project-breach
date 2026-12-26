"""Entry point of the content build.

    powershell -ExecutionPolicy Bypass -File Tools/BuildContent.ps1 [step ...]

Without arguments every step runs in order. See Tools/ContentBuild/README.md.
"""
import importlib
import os
import sys
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import unreal

STEPS = ['materials', 'weapons', 'props', 'characters', 'audio', 'fx', 'interface', 'data', 'cosmetics', 'maps']

if __name__ == '__main__':
    wanted = os.environ.get('TAC_CONTENT_STEPS', '').split() or [a for a in sys.argv[1:] if not a.startswith('-')] or STEPS
    for step in wanted:
        started = time.time()
        try:
            module = importlib.import_module('build_' + step)
            module.build()
        except Exception:
            unreal.log_error('[content] step %s failed\n%s' % (step, traceback.format_exc()))
            raise
        unreal.log('[content] step %s finished in %.1fs' % (step, time.time() - started))
