#!/usr/bin/env python3
import json, re, sys, shutil
from pathlib import Path
root=Path(sys.argv[1])
clip_case=json.loads((root/'clip-case.json').read_text()) if (root/'clip-case.json').exists() else None
menu_case=json.loads((root/'menu-case.json').read_text()) if (root/'menu-case.json').exists() else None
form_case=json.loads((root/'form-case.json').read_text()) if (root/'form-case.json').exists() else None
default_palette_case=menu_case or form_case
palette={int(k):tuple(int(v[i:i+2],16) for i in (1,3,5)) for k,v in json.loads((root/'palette.json').read_text())['palette'].items()}
ansi_re=re.compile(rb'\x1b\[([0-9;]*)m')
dec_special_graphics={
    ord('`'):'◆', ord('a'):'▒', ord('f'):'°', ord('g'):'±', ord('h'):'␋',
    ord('i'):'␌', ord('j'):'┘', ord('k'):'┐', ord('l'):'┌', ord('m'):'└',
    ord('n'):'┼', ord('o'):'⎺', ord('p'):'⎻', ord('q'):'─', ord('r'):'⎼',
    ord('s'):'⎽', ord('t'):'├', ord('u'):'┤', ord('v'):'┴', ord('w'):'┬',
    ord('x'):'│', ord('y'):'≤', ord('z'):'≥', ord('{'):'π', ord('|'):'≠',
    ord('}'):'£', ord('~'):'·',
}

def parse_ansi(path, default_colors=False):
    data=path.read_bytes(); result={}; x=y=0; fg=bg=None; bold=False; reverse=False; acs=False; i=0
    while i<len(data):
        m=ansi_re.match(data,i)
        if m:
            vals=[int(v) if v else 0 for v in m.group(1).split(b';')]
            j=0
            while j<len(vals):
                p=vals[j]
                if p==0: fg=bg=None; bold=False; reverse=False
                elif p==1: bold=True
                elif p==22: bold=False
                elif p==7: reverse=True
                elif p==27: reverse=False
                elif p==39: fg=None
                elif p==49: bg=None
                elif 30<=p<=37: fg=palette[p-30]
                elif 90<=p<=97: fg=palette[p-90+8]
                elif 40<=p<=47: bg=palette[p-40]
                elif 100<=p<=107: bg=palette[p-100+8]
                elif p in (38,48) and j+2<len(vals) and vals[j+1]==5:
                    c=palette.get(vals[j+2]); j+=2
                    if p==38: fg=c
                    else: bg=c
                elif p in (38,48) and j+4<len(vals) and vals[j+1]==2:
                    c=tuple(vals[j+2:j+5]); j+=4
                    if p==38: fg=c
                    else: bg=c
                j+=1
            i=m.end(); continue
        c=data[i]
        if c==0x0e: acs=True
        elif c==0x0f: acs=False
        elif c==10: y+=1; x=0
        elif c==13: x=0
        elif c>=32:
            ch=dec_special_graphics.get(c, chr(c)) if acs else chr(c)
            cell_fg,cell_bg=fg,bg
            if default_colors:
                if cell_fg is None: cell_fg=palette[default_palette_case['default_fg_palette_index']]
                if cell_bg is None: cell_bg=palette[default_palette_case['default_bg_palette_index']]
            if reverse: cell_fg,cell_bg=cell_bg,cell_fg
            result[(x,y)]=(ch,cell_fg,cell_bg,bold); x+=1
        i+=1
    return result

def parse_ctrl(text_path, attrs_path, default_colors=False):
    text=text_path.read_text().splitlines(); attrs=attrs_path.read_text().splitlines(); result={}
    for y,row in enumerate(text):
        if y>=len(attrs): continue
        toks=attrs[y].split()
        for x,ch in enumerate(row):
            if x>=len(toks): continue
            color,_,*flags=toks[x].partition(':')
            fg_s,bg_s=color.split('/')
            rgb=lambda s: None if s=='.' else tuple(int(s[i:i+2],16) for i in (0,2,4))
            fg_rgb=rgb(fg_s); bg_rgb=rgb(bg_s)
            if default_colors:
                if fg_rgb is None: fg_rgb=palette[default_palette_case['default_fg_palette_index']]
                if bg_rgb is None: bg_rgb=palette[default_palette_case['default_bg_palette_index']]
            result[(x,y)]=(ch,fg_rgb,bg_rgb,'b' in (flags[0] if flags else ''))
    return result

def attr_file_for(step, screen):
    # Pair screen and attrs from the same periodic frame by exact text dump.
    saved=root/'ctrlcore'/f'step{step}.attrs'
    if saved.exists(): return saved
    candidates=sorted((root/'ctrlcore').glob('TuiTest01_frame_*.txt'))
    candidates+=sorted((root/'ctrlcore'/'.dump').glob('TuiTest01_frame_*.txt'))
    target=screen.read_text().splitlines()
    for p in candidates:
        if [line.rstrip() for line in p.read_text().splitlines()]==[line.rstrip() for line in target]:
            return p.with_suffix('.attrs')
    latest=root/'ctrlcore'/'TuiTest01_latest.attrs'
    if latest.exists(): return latest
    return root/'ctrlcore'/'.dump'/'TuiTest01_latest.attrs'

steps=range(len(menu_case['selected_steps'])) if menu_case else range(len(form_case['states'])) if form_case else (0,1)
for step in steps:
    nc=parse_ansi(root/'ncurses'/f'step{step}.ansi', bool(default_palette_case))
    text=root/'ctrlcore'/f'step{step}.txt'
    attrs_file=attr_file_for(step,text)
    saved_attrs=root/'ctrlcore'/f'step{step}.attrs'
    if attrs_file.resolve()!=saved_attrs.resolve(): shutil.copyfile(attrs_file, saved_attrs)
    up=parse_ctrl(text,attrs_file,bool(default_palette_case))
    visible=sorted(set(nc)|set(up),key=lambda p:(p[1],p[0]))
    text_matches=[]; text_diffs=[]; attr_matches=[]; attr_diffs=[]; cell_matches=[]; cell_diffs=[]
    for pos in visible:
        a=nc.get(pos); b=up.get(pos)
        text_equal = a is not None and b is not None and a[0] == b[0]
        attrs_equal = a is not None and b is not None and a[1:] == b[1:]
        if text_equal: text_matches.append(pos)
        else: text_diffs.append((pos,a,b))
        if attrs_equal: attr_matches.append(pos)
        else: attr_diffs.append((pos,a,b))
        if text_equal and attrs_equal: cell_matches.append((pos,a))
        else: cell_diffs.append((pos,a,b))
    print(f'STEP {step}: text {len(text_matches)} match/{len(text_diffs)} diff; attributes {len(attr_matches)} match/{len(attr_diffs)} diff; full cells {len(cell_matches)} match/{len(cell_diffs)} diff')
    for pos,a,b in cell_diffs:
        print(f'  {pos}: ncurses={a} ctrlcore={b}')
    report = [
        f'STEP {step}',
        f'cells={len(visible)} text_matching={len(text_matches)} text_differing={len(text_diffs)}',
        f'attributes_matching={len(attr_matches)} attributes_differing={len(attr_diffs)}',
        f'full_cell_matching={len(cell_matches)} full_cell_differing={len(cell_diffs)}',
    ]
    for pos in visible:
        a=nc.get(pos); b=up.get(pos)
        text_equal = a is not None and b is not None and a[0] == b[0]
        attrs_equal = a is not None and b is not None and a[1:] == b[1:]
        report.append(f'{pos} text={"MATCH" if text_equal else "DIFF"} attrs={"MATCH" if attrs_equal else "DIFF"} ncurses={a} ctrlcore={b}')
    if clip_case:
        viewport=clip_case['viewport']; origin=clip_case['origin']; requested=clip_case['text']
        report.append(f'CLIP viewport={viewport} input_origin={origin} input={requested!r}')
        for index, char in enumerate(requested):
            pos=(origin['x'] + index, origin['y'])
            inside=(viewport['x'] <= pos[0] < viewport['x'] + viewport['width'] and
                    viewport['y'] <= pos[1] < viewport['y'] + viewport['height'])
            a=nc.get(pos); b=up.get(pos)
            observed_nc=a[0] if a is not None else None
            observed_up=b[0] if b is not None else None
            status='VISIBLE' if inside else 'CLIPPED'
            report.append(f'CLIP_CELL index={index} requested={char!r} coord={pos} expected={status} ncurses={observed_nc!r} ctrlcore={observed_up!r}')
            print(f'  CLIP_CELL step={step} {pos} expected={status} requested={char!r} ncurses={observed_nc!r} ctrlcore={observed_up!r}')
    if menu_case:
        selected=menu_case['selected_steps'][step]
        item_index=menu_case['items'].index(selected)
        pos=(menu_case['item_origin']['x'], menu_case['item_origin']['y'] + item_index)
        nc_text=''.join(nc.get((pos[0]+i,pos[1]),('',None,None,False))[0] for i in range(len(selected)))
        up_text=''.join(up.get((pos[0]+i,pos[1]),('',None,None,False))[0] for i in range(len(selected)))
        nc_style=nc.get(pos); up_style=up.get(pos)
        report.append(f'NAV_SELECTION expected={selected!r} coord={pos} ncurses_text={nc_text!r} ctrlcore_text={up_text!r} ncurses_style={nc_style} ctrlcore_style={up_style}')
        print(f'  NAV_SELECTION step={step} expected={selected!r} coord={pos} ncurses_text={nc_text!r} ctrlcore_text={up_text!r} ncurses_style={nc_style} ctrlcore_style={up_style}')
    if form_case:
        state=form_case['states'][step]
        pos=tuple(state['caret'])
        expected_marker=f"FORM active={state['active']} caret=({pos[0]},{pos[1]}) Last Name={state['last_name']} First Name={state['first_name']}"
        nc_screen=(root/'ncurses'/f'step{step}.txt').read_text()
        up_screen=text.read_text()
        nc_caret=nc.get(pos); up_caret=up.get(pos)
        nc_marker=expected_marker in nc_screen; up_marker=expected_marker in up_screen
        report.append(f'FORM_STATE expected_active={state["active"]!r} expected_last_name={state["last_name"]!r} expected_first_name={state["first_name"]!r} caret_coord={pos} ncurses_marker={nc_marker} ctrlcore_marker={up_marker} ncurses_caret_cell={nc_caret} ctrlcore_caret_cell={up_caret}')
        print(f'  FORM_STATE step={step} expected_active={state["active"]!r} caret={pos} ncurses_marker={nc_marker} ctrlcore_marker={up_marker} ncurses_caret_cell={nc_caret} ctrlcore_caret_cell={up_caret}')
    (root/f'step{step}-attribute-report.txt').write_text('\n'.join(report) + '\n')
