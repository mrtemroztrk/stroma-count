"""Build-time quoting only. The installed extension contains the whole viewer."""
from pathlib import Path
import json, sys
source=Path(sys.argv[1] if len(sys.argv)>1 else 'focus/view.html')
before,after=source.read_text().split('__DOT_DATA__')
source.with_suffix('.h').write_text(''.join(
    'static const char '+k+'[]=\n'+'\n'.join(json.dumps(line,ensure_ascii=False)
    for line in v.splitlines(keepends=True))+';\n' for k,v in [('begin_html',before),('end_html',after)]))
