# Adapted from the Metamod:Source Source 2 sample for DotaSharp.
import sys
from ambuild2 import run

parser = run.BuildParser(sourcePath=sys.path[0], api='2.2')
parser.options.add_argument('--mms_path', required=True)
parser.options.add_argument('--hl2sdk-root', required=True)
parser.options.add_argument('--sdks', choices=['dota'], default='dota')
parser.options.add_argument('--targets', choices=['x86_64'], default='x86_64')
parser.Configure()
