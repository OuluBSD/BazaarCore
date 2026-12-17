#!/usr/bin/env python3
import json, re, sys, shutil, unicodedata
from pathlib import Path
root=Path(sys.argv[1])
clip_case=json.loads((root/'clip-case.json').read_text()) if (root/'clip-case.json').exists() else None
menu_case=json.loads((root/'menu-case.json').read_text()) if (root/'menu-case.json').exists() else None
banner_case_path=root/'banner-menu-case.json'
if not banner_case_path.exists(): banner_case_path=root/'banner-wrap-case.json'
if not banner_case_path.exists(): banner_case_path=root/'banner-wrap-left-case.json'
if not banner_case_path.exists(): banner_case_path=root/'banner-pattern-case.json'
if not banner_case_path.exists(): banner_case_path=root/'banner-previous-case.json'
if not banner_case_path.exists(): banner_case_path=root/'banner-up-boundary-case.json'
banner_case=json.loads(banner_case_path.read_text()) if banner_case_path.exists() else None
form_case=json.loads((root/'form-case.json').read_text()) if (root/'form-case.json').exists() else None
skin_case=json.loads((root/'skin-case.json').read_text()) if (root/'skin-case.json').exists() else None
subwindow_case=json.loads((root/'subwindow-case.json').read_text()) if (root/'subwindow-case.json').exists() else None
wide_case=json.loads((root/'wide-input-case.json').read_text()) if (root/'wide-input-case.json').exists() else None
popup_case=json.loads((root/'popup-case.json').read_text()) if (root/'popup-case.json').exists() else None
gallery_case=json.loads((root/'case.json').read_text()) if (root/'case.json').exists() and json.loads((root/'case.json').read_text()).get('case') else None
default_palette_case=menu_case or banner_case or form_case or skin_case or subwindow_case or wide_case or popup_case or gallery_case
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
    data=path.read_bytes(); result={}; x=y=0; fg=bg=None; bold=False; underline=False; reverse=False; acs=False; i=0
    while i<len(data):
        m=ansi_re.match(data,i)
        if m:
            vals=[int(v) if v else 0 for v in m.group(1).split(b';')]
            j=0
            while j<len(vals):
                p=vals[j]
                if p==0: fg=bg=None; bold=False; underline=False; reverse=False
                elif p==1: bold=True
                elif p==22: bold=False
                elif p==4: underline=True
                elif p==24: underline=False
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
        elif c==9:
            target=(x+8)&~7
            while x<target:
                cell_fg,cell_bg=fg,bg
                if default_colors:
                    if cell_fg is None: cell_fg=palette[default_palette_case['default_fg_palette_index']]
                    if cell_bg is None: cell_bg=palette[default_palette_case['default_bg_palette_index']]
                if reverse: cell_fg,cell_bg=cell_bg,cell_fg
                result[(x,y)]=(' ',cell_fg,cell_bg,bold,underline)
                x+=1
        elif c>=32:
            if c >= 0x80:
                ch=data[i:].decode('utf-8', errors='replace')[0]
                i += len(ch.encode('utf-8', errors='replace')) - 1
            else:
                ch=dec_special_graphics.get(c, chr(c)) if acs else chr(c)
            cell_fg,cell_bg=fg,bg
            if default_colors:
                if cell_fg is None: cell_fg=palette[default_palette_case['default_fg_palette_index']]
                if cell_bg is None: cell_bg=palette[default_palette_case['default_bg_palette_index']]
            if reverse: cell_fg,cell_bg=cell_bg,cell_fg
            width=cell_width(ch)
            if width == 0:
                if (x-1,y) in result:
                    prev=result[(x-1,y)]
                    result[(x-1,y)]=(prev[0]+ch,*prev[1:])
            else:
                result[(x,y)]=(ch,cell_fg,cell_bg,bold,underline)
                if width == 2:
                    result[(x+1,y)]=('\0',cell_fg,cell_bg,bold,underline)
                x+=width
        i+=1
    return result

def cell_width(ch):
    if unicodedata.combining(ch): return 0
    return 2 if unicodedata.east_asian_width(ch) in ('W','F') else 1

def parse_ctrl(text_path, attrs_path, default_colors=False):
    text=text_path.read_text().splitlines(); attrs=attrs_path.read_text().splitlines(); result={}
    for y,row in enumerate(text):
        if y>=len(attrs): continue
        toks=attrs[y].split()
        extent=sum(cell_width(ch) for ch in row)
        if wide_case:
            for i,tok in enumerate(toks):
                color,_,flags=tok.partition(':')
                if color != './000000' or flags:
                    extent=max(extent,i+1)
        if gallery_case:
            # Gallery attribute dumps contain one token per terminal cell,
            # including cells after capture-pane trimmed a row's trailing spaces.
            extent=max(extent,len(toks))
        x=0
        chars=iter(row)
        while x<min(extent,len(toks)):
            ch=next(chars,' ')
            color,_,*flags=toks[x].partition(':')
            fg_s,bg_s=color.split('/')
            rgb=lambda s: None if s=='.' else tuple(int(s[i:i+2],16) for i in (0,2,4))
            fg_rgb=rgb(fg_s); bg_rgb=rgb(bg_s)
            if default_colors:
                if fg_rgb is None: fg_rgb=palette[default_palette_case['default_fg_palette_index']]
                if bg_rgb is None: bg_rgb=palette[default_palette_case['default_bg_palette_index']]
            flags = flags[0] if flags else ''
            width=cell_width(ch)
            if width == 0:
                if (x-1,y) in result:
                    prev=result[(x-1,y)]
                    result[(x-1,y)]=(prev[0]+ch,*prev[1:])
                continue
            result[(x,y)]=(ch,fg_rgb,bg_rgb,'b' in flags,'u' in flags)
            if width == 2 and x+1 < len(toks):
                cont_color,_,*cont_flags=toks[x+1].partition(':')
                cont_fg,cont_bg=cont_color.split('/')
                cont_fg_rgb=rgb(cont_fg); cont_bg_rgb=rgb(cont_bg)
                if default_colors:
                    if cont_fg_rgb is None: cont_fg_rgb=palette[default_palette_case['default_fg_palette_index']]
                    if cont_bg_rgb is None: cont_bg_rgb=palette[default_palette_case['default_bg_palette_index']]
                cont_flags=cont_flags[0] if cont_flags else ''
                result[(x+1,y)]=('\0',cont_fg_rgb,cont_bg_rgb,'b' in cont_flags,'u' in cont_flags)
            x+=width
    return result

def attr_file_for(step, screen):
    # Pair screen and attrs from the same periodic frame by exact text dump.
    saved=root/'ctrlcore'/f'step{step}.attrs'
    if saved.exists(): return saved
    app=gallery_case.get('application', 'TuiTest01') if gallery_case else 'TuiTest01'
    candidates=sorted((root/'ctrlcore').glob(f'{app}_frame_*.txt'))
    candidates+=sorted((root/'ctrlcore'/'.dump').glob(f'{app}_frame_*.txt'))
    target=screen.read_text().splitlines()
    for p in candidates:
        if [line.rstrip() for line in p.read_text().splitlines()]==[line.rstrip() for line in target]:
            return p.with_suffix('.attrs')
    latest=root/'ctrlcore'/f'{app}_latest.attrs'
    if latest.exists(): return latest
    return root/'ctrlcore'/'.dump'/f'{app}_latest.attrs'

def ansi_attrs_dump(cells, path):
    rows=[]
    for (x,y),(ch,fg,bg,bold,underline) in sorted(cells.items(),key=lambda item:(item[0][1],item[0][0])):
        fg_text='.' if fg is None else ''.join(f'{v:02X}' for v in fg)
        bg_text='.' if bg is None else ''.join(f'{v:02X}' for v in bg)
        rows.append(f'{x},{y}\t{ch!r}\t{fg_text}/{bg_text}\tbold={int(bold)} underline={int(underline)}')
    path.write_text('\n'.join(rows)+'\n')

def find_text_cell(screen_path, token):
    for y,row in enumerate(screen_path.read_text().splitlines()):
        x=row.find(token)
        if x >= 0:
            return (x,y)
    return None

steps=range(len(menu_case['selected_steps'])) if menu_case else range(len(banner_case['states'])) if banner_case else range(len(form_case['states'])) if form_case else range(len(skin_case['states'])) if skin_case else range(len(subwindow_case['states'])) if subwindow_case else range(len(wide_case['states'])) if wide_case else range(len(popup_case['states'])) if popup_case else range(len(gallery_case['states'])) if gallery_case else (0,1)
gallery_reports=[]
for step in steps:
    nc=parse_ansi(root/'ncurses'/f'step{step}.ansi', bool(default_palette_case))
    if gallery_case and gallery_case.get('case') in ('button', 'label', 'forms', 'calendar', 'docedit'):
        # capture-pane ANSI omits untouched cells; a cleared ncurses screen
        # still contains terminal-default blank cells at those coordinates.
        default_cell=(' ', palette[gallery_case['default_fg_palette_index']],
                      palette[gallery_case['default_bg_palette_index']], False, False)
        for y in range(gallery_case['screen']['height']):
            for x in range(gallery_case['screen']['width']):
                nc.setdefault((x,y), default_cell)
    if gallery_case:
        ansi_attrs_dump(nc, root/'ncurses'/f'step{step}.attrs')
    text=root/'ctrlcore'/f'step{step}.txt'
    attrs_file=attr_file_for(step,text)
    saved_attrs=root/'ctrlcore'/f'step{step}.attrs'
    if attrs_file.resolve()!=saved_attrs.resolve(): shutil.copyfile(attrs_file, saved_attrs)
    if skin_case:
        # DumpAttrs reports RGB fields and loses Color::Special ANSI slot ids;
        # the CtrlCore ANSI stream preserves those slots for palette lookup.
        up=parse_ansi(root/'ctrlcore'/f'step{step}.ansi', bool(default_palette_case))
    else:
        up=parse_ctrl(text,attrs_file,bool(default_palette_case))
    visible_cells=set(nc)|set(up)
    if gallery_case and gallery_case.get('case') in ('calendar', 'docedit'):
        fg=palette[gallery_case['default_fg_palette_index']]
        bg=palette[gallery_case['default_bg_palette_index']]
        default=(' ',fg,bg,False,False)
        visible_cells={p for p in visible_cells if nc.get(p,default)!=default or up.get(p,default)!=default}
    if popup_case:
        default_cell=(' ', palette[popup_case['default_fg_palette_index']], palette[popup_case['default_bg_palette_index']], False, False)
        visible_cells={pos for pos in visible_cells if nc.get(pos,default_cell)!=default_cell or up.get(pos,default_cell)!=default_cell}
    visible=sorted(visible_cells,key=lambda p:(p[1],p[0]))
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
    if not (gallery_case and gallery_case.get('case') in ('calendar', 'docedit')):
        for pos,a,b in cell_diffs:
            print(f'  {pos}: ncurses={a} ctrlcore={b}')
    report = [
        f'STEP {step}',
        f'cells={len(visible)} text_matching={len(text_matches)} text_differing={len(text_diffs)}',
        f'attributes_matching={len(attr_matches)} attributes_differing={len(attr_diffs)}',
        f'full_cell_matching={len(cell_matches)} full_cell_differing={len(cell_diffs)}',
    ]
    if gallery_case:
        regions=gallery_case.get('control_regions')
        region=regions[step] if regions else gallery_case['control_region']
        inside=[p for p in visible if region['x'] <= p[0] < region['x']+region['width'] and region['y'] <= p[1] < region['y']+region['height']]
        outside=[p for p in visible if p not in set(inside)]
        def summarize(points):
            tm=ad=fm=0
            for p in points:
                a=nc.get(p); b=up.get(p)
                te=a is not None and b is not None and a[0]==b[0]
                ae=a is not None and b is not None and a[1:]==b[1:]
                tm+=int(te); ad+=int(ae); fm+=int(te and ae)
            return (len(points), tm, len(points)-tm, ad, len(points)-ad, fm, len(points)-fm)
        region_stats=summarize(inside); chrome_stats=summarize(outside)
        gallery_label={'menubar':'MENUBAR_CONTROL_REGION', 'button':'BUTTON_CONTROL_REGION',
                       'label':'LABEL_CONTROL_REGION',
                       'splitter':'SPLITTER_CONTROL_REGION', 'calendar':'CALENDAR_CONTROL_REGION'}.get(gallery_case.get('case'), 'GALLERY_CONTROL_REGION')
        region_line=(f"{gallery_label} bounds=({region['x']},{region['y']},{region['width']},{region['height']}) "
                     f"cells={region_stats[0]} text={region_stats[1]} match/{region_stats[2]} diff "
                     f"attrs={region_stats[3]} match/{region_stats[4]} diff full={region_stats[5]} match/{region_stats[6]} diff")
        chrome_line=(f"HARNESS_CHROME_OUTSIDE_{gallery_label} cells={chrome_stats[0]} text={chrome_stats[1]} match/{chrome_stats[2]} diff "
                     f"attrs={chrome_stats[3]} match/{chrome_stats[4]} diff full={chrome_stats[5]} match/{chrome_stats[6]} diff")
        report.extend([region_line, chrome_line])
        gallery_reports.extend([region_line, chrome_line])
        print(f'  {region_line}')
        print(f'  {chrome_line}')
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
    if banner_case:
        state=banner_case['states'][step]
        nc_screen=(root/'ncurses'/f'step{step}.txt').read_text()
        up_screen=text.read_text()
        expected_marker=f"BANNER step={step} active={state['active']} item={state['item']}"
        file_pos=tuple(banner_case['banner_samples']['file'])
        select_pos=tuple(banner_case['banner_samples']['select'])
        item_index=banner_case['item_names'].index(state['item'])
        origin=tuple(banner_case['menu_origin'])
        item_pos=(origin[0],origin[1] + item_index - (1 if state['active']=='Select' else 0))
        samples=[]
        for label,pos in [('File',file_pos),('Select',select_pos),('item',item_pos)]:
            samples.append(f'{label}@{pos}:ncurses={nc.get(pos)}:ctrlcore={up.get(pos)}')
        line=(f"BANNER_STATE expected_active={state['active']!r} expected_item={state['item']!r} "
              f"marker_ncurses={expected_marker in nc_screen} marker_ctrlcore={expected_marker in up_screen} "
              + ' '.join(samples))
        report.append(line)
        print(f'  {line}')
    if gallery_case and gallery_case.get('case')=='menubar':
        state=gallery_case['states'][step]
        expected_nc_marker=state['ncurses_marker']
        expected_cc_marker=state['ctrlcore_marker']
        nc_path=root/'ncurses'/f'step{step}.txt'
        cc_path=root/'ctrlcore'/f'step{step}.txt'
        nc_marker=expected_nc_marker in nc_path.read_text()
        cc_marker=expected_cc_marker in cc_path.read_text()
        state_line=(f"MENUBAR_STATE step={step} expected_ncurses_marker={expected_nc_marker!r} "
                    f"ncurses_marker={nc_marker} expected_ctrlcore_marker={expected_cc_marker!r} "
                    f"ctrlcore_marker={cc_marker} ncurses_selected={state['ncurses_selected']!r} "
                    f"ctrlcore_selected={state['ctrlcore_selected']!r}")
        report.append(state_line)
        gallery_reports.append(state_line)
        print(f'  {state_line}')
        for token in gallery_case['sample_texts']:
            nc_pos=find_text_cell(nc_path, token)
            cc_pos=find_text_cell(cc_path, token)
            nc_cell=nc.get(nc_pos) if nc_pos is not None else None
            cc_cell=up.get(cc_pos) if cc_pos is not None else None
            sample=(f"MENUBAR_CELL token={token!r} ncurses_coord={nc_pos} ncurses_cell={nc_cell} "
                    f"ctrlcore_coord={cc_pos} ctrlcore_cell={cc_cell}")
            report.append(sample)
            gallery_reports.append(sample)
        nc_selected=state['ncurses_selected']
        cc_selected=state['ctrlcore_selected']
        nc_token=nc_selected if nc_selected != 'none' else 'Open'
        cc_token=cc_selected if cc_selected != 'none' else 'Open'
        nc_pos=find_text_cell(nc_path, nc_token) if nc_selected != 'none' else None
        cc_pos=find_text_cell(cc_path, cc_token) if cc_selected != 'none' else None
        nc_cell=nc.get(nc_pos) if nc_pos is not None else None
        cc_cell=up.get(cc_pos) if cc_pos is not None else None
        selection=(f"MENUBAR_SELECTION expected_ncurses={nc_selected!r} ncurses_coord={nc_pos} ncurses_cell={nc_cell} "
                   f"expected_ctrlcore={cc_selected!r} ctrlcore_coord={cc_pos} ctrlcore_cell={cc_cell}")
        report.append(selection)
        gallery_reports.append(selection)
    if gallery_case and gallery_case.get('case')=='splitter':
        state=gallery_case['states'][step]
        nc_path=root/'ncurses'/f'step{step}.txt'
        cc_path=root/'ctrlcore'/f'step{step}.txt'
        nc_screen=nc_path.read_text(); cc_screen=cc_path.read_text()
        state_line=(f"SPLITTER_STATE step={step} ncurses_marker={state['ncurses_marker'] in nc_screen} "
                    f"ctrlcore_marker={state['ctrlcore_marker'] in cc_screen}")
        report.append(state_line); gallery_reports.append(state_line); print(f'  {state_line}')
        for token in gallery_case['sample_texts']:
            nc_pos=find_text_cell(nc_path,token); cc_pos=find_text_cell(cc_path,token)
            sample=(f"SPLITTER_CELL token={token!r} ncurses_coord={nc_pos} ctrlcore_coord={cc_pos} "
                    f"ncurses_cell={nc.get(nc_pos) if nc_pos is not None else None} "
                    f"ctrlcore_cell={up.get(cc_pos) if cc_pos is not None else None}")
            report.append(sample); gallery_reports.append(sample)
        for label,screen in [('ncurses',nc_screen),('ctrlcore',cc_screen)]:
            for prefix in ('ROOT L=','NEST T=','NEST_TOP_VIEW=','FRAME left='):
                line=next((row for row in screen.splitlines() if row.startswith(prefix)),None)
                if line:
                    geometry=f'SPLITTER_GEOMETRY side={label} {line}'
                    report.append(geometry); gallery_reports.append(geometry)
        if step == 2:
            for side in ('ncurses','ctrlcore'):
                path=root/side/'mouse-report.txt'
                event_text=path.read_text().strip().replace('\n','; ') if path.exists() else 'missing'
                line=f'SPLITTER_MOUSE side={side} {event_text}'
                report.append(line); gallery_reports.append(line)
        if step == 3:
            for side in ('ncurses','ctrlcore'):
                path=root/side/'resize-verification.txt'
                resize_text=path.read_text().strip() if path.exists() else 'missing'
                line=f'SPLITTER_RESIZE side={side} {resize_text}'
                report.append(line); gallery_reports.append(line)
    if gallery_case and gallery_case.get('case')=='button':
        state=gallery_case['states'][step]
        nc_path=root/'ncurses'/f'step{step}.txt'
        cc_path=root/'ctrlcore'/f'step{step}.txt'
        nc_screen=nc_path.read_text(); cc_screen=cc_path.read_text()
        nc_marker=state['ncurses_marker'] in nc_screen
        cc_marker=state['ctrlcore_marker'] in cc_screen
        state_line=(f"BUTTON_STATE step={step} state={state['target_state']} selected={state['selected']} "
                    f"activated={int(state['activated'])} disabled={int(state['disabled'])} "
                    f"marker_ncurses={nc_marker} marker_ctrlcore={cc_marker}")
        report.append(state_line); gallery_reports.append(state_line); print(f'  {state_line}')
        for token in gallery_case['sample_texts']:
            nc_pos=find_text_cell(nc_path, token); cc_pos=find_text_cell(cc_path, token)
            sample=(f"BUTTON_CELL token={token!r} ncurses_coord={nc_pos} ctrlcore_coord={cc_pos} "
                    f"ncurses_cell={nc.get(nc_pos) if nc_pos is not None else None} "
                    f"ctrlcore_cell={up.get(cc_pos) if cc_pos is not None else None}")
            report.append(sample); gallery_reports.append(sample)
    if gallery_case and gallery_case.get('case')=='label':
        state=gallery_case['states'][step]
        nc_path=root/'ncurses'/f'step{step}.txt'
        cc_path=root/'ctrlcore'/f'step{step}.txt'
        nc_screen=nc_path.read_text(); cc_screen=cc_path.read_text()
        nc_marker=state['ncurses_marker'] in nc_screen
        cc_marker=state['ctrlcore_marker'] in cc_screen
        name_nc=find_text_cell(nc_path, 'Name:'); name_cc=find_text_cell(cc_path, 'Name:')
        nc_key=nc.get(name_nc) if name_nc is not None else None
        cc_key=up.get(name_cc) if name_cc is not None else None
        state_line=(f"LABEL_STATE step={step} focus={state['focus']} key_visible={int(state['key_visible'])} "
                    f"marker_ncurses={nc_marker} marker_ctrlcore={cc_marker} "
                    f"name_coord_ncurses={name_nc} name_coord_ctrlcore={name_cc} "
                    f"first_name_cell_ncurses={nc_key} first_name_cell_ctrlcore={cc_key}")
        report.append(state_line); gallery_reports.append(state_line); print(f'  {state_line}')
        cursors = {}
        for side in ('ncurses', 'ctrlcore'):
            cursor_path = root/side/f'step{step}.cursor.txt'
            cursors[side] = cursor_path.read_text().strip() if cursor_path.exists() else 'missing'
        cursor_line = f"LABEL_CURSOR step={step} ncurses={cursors['ncurses']} ctrlcore={cursors['ctrlcore']}"
        report.append(cursor_line); gallery_reports.append(cursor_line); print(f'  {cursor_line}')
        for token in gallery_case['sample_texts']:
            nc_pos=find_text_cell(nc_path, token); cc_pos=find_text_cell(cc_path, token)
            sample=(f"LABEL_CELL token={token!r} ncurses_coord={nc_pos} ctrlcore_coord={cc_pos} "
                    f"ncurses_cell={nc.get(nc_pos) if nc_pos is not None else None} "
                    f"ctrlcore_cell={up.get(cc_pos) if cc_pos is not None else None}")
            report.append(sample); gallery_reports.append(sample)
    if gallery_case and gallery_case.get('case')=='forms':
        state=gallery_case['states'][step]
        nc_path=root/'ncurses'/f'step{step}.txt'
        cc_path=root/'ctrlcore'/f'step{step}.txt'
        nc_screen=nc_path.read_text(); cc_screen=cc_path.read_text()
        nc_marker=state['ncurses_marker'] in nc_screen
        cc_marker=state['ctrlcore_marker'] in cc_screen
        state_line=(f"FORM_GALLERY_STATE step={step} focus={state['focus']} option={state['option']} "
                    f"marker_ncurses={nc_marker} marker_ctrlcore={cc_marker}")
        report.append(state_line); gallery_reports.append(state_line); print(f'  {state_line}')
        cursors = {}
        for side in ('ncurses', 'ctrlcore'):
            cursor_path=root/side/f'step{step}.cursor.txt'
            cursors[side]=cursor_path.read_text().strip() if cursor_path.exists() else 'missing'
        cursor_line=f"FORM_GALLERY_CURSOR step={step} ncurses={cursors['ncurses']} ctrlcore={cursors['ctrlcore']}"
        report.append(cursor_line); gallery_reports.append(cursor_line); print(f'  {cursor_line}')
        nc_toggle=find_text_cell(nc_path, '[x]' if state['option'] else '[ ]')
        cc_toggle=find_text_cell(cc_path, '☑' if state['option'] else '☐')
        toggle_line=f"FORM_GALLERY_TOGGLE step={step} value={state['option']} ncurses_coord={nc_toggle} ctrlcore_coord={cc_toggle}"
        report.append(toggle_line); gallery_reports.append(toggle_line); print(f'  {toggle_line}')
        for token in gallery_case['sample_texts']:
            nc_pos=find_text_cell(nc_path, token); cc_pos=find_text_cell(cc_path, token)
            sample=(f"FORM_GALLERY_CELL token={token!r} ncurses_coord={nc_pos} ctrlcore_coord={cc_pos} "
                    f"ncurses_cell={nc.get(nc_pos) if nc_pos is not None else None} "
                    f"ctrlcore_cell={up.get(cc_pos) if cc_pos is not None else None}")
            report.append(sample); gallery_reports.append(sample)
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
    if skin_case:
        expected_focus=skin_case['states'][step]
        marker=f'SKIN state={step} focus={expected_focus} selected=Selected'
        nc_screen=(root/'ncurses'/f'step{step}.txt').read_text()
        up_screen=text.read_text()
        nc_marker=marker in nc_screen; up_marker=marker in up_screen
        controls=[]
        for item in skin_case['buttons']:
            x,y,width,height=item['rect']
            pos=(x,y)
            nc_cells=[nc.get((cx,cy)) for cy in range(y,y+height) for cx in range(x,x+width)]
            up_cells=[up.get((cx,cy)) for cy in range(y,y+height) for cx in range(x,x+width)]
            if item.get('selected') is not None:
                expected_pair=item['selected']
            elif expected_focus == item['label']:
                expected_pair=item['focus']
            else:
                expected_pair=item['normal']
            expected_fg=palette[expected_pair[0]]; expected_bg=palette[expected_pair[1]]
            expected_underline=expected_focus == item['label']
            observed_nc=nc.get(pos); observed_up=up.get(pos)
            controls.append(f'{item["label"]}@{pos} expected={expected_fg}/{expected_bg} underline={expected_underline} ncurses_origin={observed_nc} ctrlcore_origin={observed_up}')
        report.append(f'SKIN_STATE expected_focus={expected_focus!r} selected="Selected" ncurses_marker={nc_marker} ctrlcore_marker={up_marker}')
        report.extend('SKIN_CONTROL '+line for line in controls)
        print(f'  SKIN_STATE step={step} expected_focus={expected_focus!r} ncurses_marker={nc_marker} ctrlcore_marker={up_marker}')
        for line in controls:
            print(f'  SKIN_CONTROL step={step} {line}')
    if subwindow_case:
        state=subwindow_case['states'][step]
        child=subwindow_case['child']
        backing=tuple(child['backing_sample'])
        border=tuple(child['border_sample'])
        expected_backing='P' if state != 'child-present' else ' '
        expected_border='┌' if state == 'child-present' else 'P'
        nc_backing=nc.get(backing); up_backing=up.get(backing)
        nc_border=nc.get(border); up_border=up.get(border)
        nc_marker=f'SUBWIN step={step} state={state}' in (root/'ncurses'/f'step{step}.txt').read_text()
        up_marker=f'SUBWIN step={step} state={state}' in text.read_text()
        line=(f'SUBWIN_STATE expected={state!r} marker_ncurses={nc_marker} marker_ctrlcore={up_marker} '
              f'backing@{backing} expected_char={expected_backing!r} ncurses={nc_backing} ctrlcore={up_backing} '
              f'border@{border} expected_char={expected_border!r} ncurses={nc_border} ctrlcore={up_border}')
        report.append(line)
        print(f'  {line}')
    if gallery_case and gallery_case.get('case')=='calendar':
        state=gallery_case['states'][step]
        nc_screen=root/'ncurses'/f'step{step}.txt'
        up_screen=text
        def find_calendar_day(path, day):
            token=str(int(day))
            for y,row in enumerate(path.read_text().splitlines()[:18]):
                x=row.find(token)
                if x >= 0: return (x,y)
            return None
        nc_pos=find_calendar_day(nc_screen,state['selected'])
        up_pos=find_calendar_day(up_screen,state['selected'])
        nc_marker=state['ncurses_marker'] in nc_screen.read_text()
        up_marker=state['ctrlcore_marker'] in up_screen.read_text()
        nc_cells=[nc.get((nc_pos[0]+i,nc_pos[1])) for i in range(len(state['selected']))] if nc_pos else []
        up_cells=[up.get((up_pos[0]+i,up_pos[1])) for i in range(len(state['selected']))] if up_pos else []
        line=(f"CALENDAR_STATE expected_date={state['ncurses_marker'].split('date=')[1].split()[0]} "
              f"month={state['month']!r} selected_day={state['selected']} marker_ncurses={nc_marker} marker_ctrlcore={up_marker} "
              f"selected_day_cells_ncurses@{nc_pos}={nc_cells} ctrlcore@{up_pos}={up_cells}")
        report.append(line)
        print(f'  {line}')
    if gallery_case and gallery_case.get('case')=='docedit':
        state=gallery_case['states'][step]
        nc_screen=root/'ncurses'/f'step{step}.txt'
        up_screen=text
        marker_re=re.compile(r'DOC s=(\d+) pos=(\d+) logical=(\d+),(\d+) cell=(\d+),(\d+) scroll=(\d+)')
        def doc_marker(path):
            for line in path.read_text().splitlines():
                m=marker_re.search(line)
                if m: return tuple(map(int,m.groups()))
            return None
        nc_state=doc_marker(nc_screen); up_state=doc_marker(up_screen)
        def visible_editor(path):
            rows=path.read_text().splitlines()
            return [r.rstrip() for r in rows[2:12]]
        nc_view=visible_editor(nc_screen); up_view=visible_editor(up_screen)
        def caret_cell(cells, record):
            return cells.get((record[4],record[5])) if record else None
        nc_marker=state['marker'] in nc_screen.read_text()
        up_marker=state['marker'] in up_screen.read_text()
        line=(f"DOCEDIT_STATE description={state['description']!r} marker_ncurses={nc_marker} marker_ctrlcore={up_marker} "
              f"ncurses_state={nc_state} ctrlcore_state={up_state} "
              f"caret_attr_ncurses={caret_cell(nc,nc_state)} caret_attr_ctrlcore={caret_cell(up,up_state)} "
              f"visible_lines_equal={nc_view==up_view} ncurses_lines={nc_view!r} ctrlcore_lines={up_view!r}")
        report.append(line)
        print(f'  {line}')
    if wide_case:
        state=wide_case['states'][step]
        field=wide_case['field']; origin=field['origin']; caret=tuple(state['caret'])
        expected_marker=f"WIDE step={step} value={state['value']} caret=({caret[0]},{caret[1]}) occupied={','.join(str(x) for x in state['occupied']) if state['occupied'] else 'none'}"
        nc_screen=(root/'ncurses'/f'step{step}.txt').read_text()
        up_screen=text.read_text()
        nc_marker=expected_marker in nc_screen; up_marker=expected_marker in up_screen
        cell_rows=[]
        for col in range(origin[0], origin[0]+field['width']):
            nc_cell=nc.get((col,origin[1])); up_cell=up.get((col,origin[1]))
            expected='OCCUPIED' if col in state['occupied'] else 'FIELD'
            cell_rows.append(f'{col}:{expected}:ncurses={nc_cell}:ctrlcore={up_cell}')
        line=(f'WIDE_STATE expected_value={state["value"]!r} expected_caret={caret} expected_occupied={state["occupied"]} '
              f'marker_ncurses={nc_marker} marker_ctrlcore={up_marker} field='+'; '.join(cell_rows))
        report.append(line)
        print(f'  {line}')
    if popup_case:
        state=popup_case['states'][step]
        expected_focus=popup_case['focus'][step]
        popup=popup_case['popup']
        parent_pos=tuple(popup['parent_sample'])
        popup_pos=tuple(popup['popup_sample'])
        border_pos=tuple(popup['border_sample'])
        expected_parent=popup_case['sample_chars']['parent'] if state != 'open' else ' '
        expected_popup=popup_case['sample_chars']['popup'] if state == 'open' else None
        expected_border=popup_case['sample_chars']['border'] if state == 'open' else ' '
        nc_marker=f'POPUP step={step} state={state} focus={expected_focus}' in (root/'ncurses'/f'step{step}.txt').read_text()
        up_marker=f'POPUP step={step} state={state} focus={expected_focus}' in text.read_text()
        line=(f'POPUP_STATE expected={state!r} focus={expected_focus!r} marker_ncurses={nc_marker} marker_ctrlcore={up_marker} '
              f'parent_sample@{parent_pos} expected={expected_parent!r} ncurses={nc.get(parent_pos)} ctrlcore={up.get(parent_pos)} '
              f'popup_sample@{popup_pos} expected={expected_popup!r} ncurses={nc.get(popup_pos)} ctrlcore={up.get(popup_pos)} '
              f'border_sample@{border_pos} expected={expected_border!r} ncurses={nc.get(border_pos)} ctrlcore={up.get(border_pos)}')
        report.append(line)
        print(f'  {line}')
    (root/f'step{step}-attribute-report.txt').write_text('\n'.join(report) + '\n')
if gallery_case:
    (root/'gallery-coordinate-report.txt').write_text('\n'.join(gallery_reports)+'\n')
