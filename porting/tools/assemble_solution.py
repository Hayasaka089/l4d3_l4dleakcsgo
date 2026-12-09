from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('assemble_everything_terror.py')),run_name='__main__')
