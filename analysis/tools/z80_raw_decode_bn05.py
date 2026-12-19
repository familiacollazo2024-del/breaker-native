#!/usr/bin/env python3
"""Raw-byte Z80 instruction decoder and reachable CFG extractor for Breaker.

The binary is mapped at --origin (default 0x8100). This is an instruction
boundary decoder for reachable control flow, not a full disassembler: indirect
jumps and computed targets are reported as unresolved exits. Prefixes and the
standard Z80 opcode families are length-decoded; undocumented ED opcodes are
kept as 2-byte instructions rather than guessed as data.
"""
from __future__ import annotations
import argparse, json
from collections import Counter, deque
from pathlib import Path

COND = ['NZ','Z','NC','C','PO','PE','P','M']
REG = ['B','C','D','E','H','L','(HL)','A']
RP = ['BC','DE','HL','SP']
RP2 = ['BC','DE','HL','AF']
ALU = ['ADD A','ADC A','SUB','SBC A','AND','XOR','OR','CP']

class DecodeError(Exception): pass

def u8(b, i): return b[i] if 0 <= i < len(b) else None
def u16(b, i):
    if i < 0 or i+1 >= len(b): return None
    return b[i] | (b[i+1] << 8)
def signed(v): return v-256 if v & 0x80 else v

def decode(data: bytes, pc: int, origin: int=0x8100):
    off=pc-origin
    if off<0 or off>=len(data): raise DecodeError('PC fora da imagem')
    p=off; prefixes=[]
    while u8(data,p) in (0xDD,0xFD):
        prefixes.append(u8(data,p)); p+=1
        if len(prefixes)>8: raise DecodeError('sequência excessiva de prefixos')
    op=u8(data,p)
    if op is None: raise DecodeError('opcode truncado')
    prefix=prefixes[-1] if prefixes else None
    index='IX' if prefix==0xDD else 'IY'
    extra=len(prefixes)
    mnem=''; operands=[]; flow='next'; target=None; indirect=False
    size=1
    if op==0xCB:
        if prefix:
            d=u8(data,p+1); cb=u8(data,p+2)
            if d is None or cb is None: raise DecodeError('DD/FD CB truncado')
            size=3; r=f'({index}{signed(d):+d})'
        else:
            cb=u8(data,p+1)
            if cb is None: raise DecodeError('CB truncado')
            size=2; r=REG[cb&7]
        x,y,z=cb>>6,(cb>>3)&7,cb&7
        names=['RLC','RRC','RL','RR','SLA','SRA','SLL','SRL']
        if x==0: mnem=names[y]; operands=[r]
        elif x==1: mnem='BIT'; operands=[str(y),r]
        elif x==2: mnem='RES'; operands=[str(y),r]
        else: mnem='SET'; operands=[str(y),r]
    elif op==0xED:
        e=u8(data,p+1)
        if e is None: raise DecodeError('ED truncado')
        size=2
        if e in (0x43,0x4B,0x53,0x5B,0x63,0x6B,0x73,0x7B):
            nn=u16(data,p+2); size=4; rp=['BC','DE','HL','SP'][(e>>4)&3]
            mnem='LD'; operands=[f'({nn:04X})' if e&8==0 else rp, rp if e&8==0 else f'({nn:04X})']
        elif e in (0x44,0x4C,0x54,0x5C,0x64,0x6C,0x74,0x7C): mnem='NEG'
        elif e in (0x45,0x55,0x65,0x75): mnem='RETN'; flow='return'
        elif e in (0x4D,0x5D,0x6D,0x7D): mnem='RETI'; flow='return'
        elif e in (0x46,0x4E,0x66,0x6E): mnem='IM'; operands=['0']
        elif e in (0x56,0x76): mnem='IM'; operands=['1']
        elif e in (0x5E,0x7E): mnem='IM'; operands=['2']
        elif e in (0x47,0x4F,0x57,0x5F,0x67,0x6F):
            mnem='LD'; operands=[{0x47:'I,A',0x4F:'R,A',0x57:'A,I',0x5F:'A,R',0x67:'(HL),A',0x6F:'A,(HL)'}[e]]
        elif e in (0xA0,0xA8,0xB0,0xB8,0xA1,0xA9,0xB1,0xB9,0xA2,0xAA,0xB2,0xBA,0xA3,0xAB,0xB3,0xBB):
            mnem={0:'LDI',1:'CPI',2:'INI',3:'OUTI'}[(e&3)] if e<0xA8 else {0:'LDD',1:'CPD',2:'IND',3:'OUTD'}[(e&3)]
            if e&0x10: mnem += 'R'
        else: mnem='ED'; operands=[f'{e:02X}']
    else:
        x,y,z=op>>6,(op>>3)&7,op&7
        if x==0:
            if z==0:
                if y==0: mnem='NOP'
                elif y==1: mnem='EX'; operands=['AF,AF\'']
                elif y==2:
                    d=u8(data,p+1); size=2; mnem='DJNZ'; target=(pc+extra+size+signed(d))&0xFFFF if d is not None else None; flow='conditional'
                elif y==3:
                    d=u8(data,p+1); size=2; mnem='JR'; target=(pc+extra+size+signed(d))&0xFFFF if d is not None else None; flow='jump'
                else:
                    d=u8(data,p+1); size=2; mnem='JR'; operands=[COND[y-4]]; target=(pc+extra+size+signed(d))&0xFFFF if d is not None else None; flow='conditional'
            elif z==1:
                if y&1: mnem='ADD'; operands=[('IX' if prefix==0xDD else 'IY') if prefix else 'HL',RP[y>>1]]
                else:
                    nn=u16(data,p+1); size=3; mnem='LD'; operands=[RP[y>>1],f'{nn:04X}' if nn is not None else '????']
            elif z==2:
                mnem='LD'; pairs=[('(BC),A','A,(BC)'),('(DE),A','A,(DE)'),('(NN),HL','HL,(NN)'),('(NN),A','A,(NN)')]
                pair=pairs[y>>1][y&1]
                if y>>1>=2: size=3; nn=u16(data,p+1); pair=pair.replace('NN',f'{nn:04X}' if nn is not None else '????')
                operands=[pair]
            elif z==3: mnem='DEC' if y&1 else 'INC'; operands=[RP[y>>1]]
            elif z in (4,5): mnem='DEC' if z==5 else 'INC'; operands=[REG[y]]
            elif z==6:
                n=u8(data,p+1); size=2; mnem='LD'; operands=[REG[y],f'{n:02X}' if n is not None else '??']
            elif z==7:
                mnem=['RLCA','RRCA','RLA','RRA','DAA','CPL','SCF','CCF'][y]
        elif x==1:
            if op==0x76: mnem='HALT'; flow='halt'
            else: mnem='LD'; operands=[REG[y],REG[z]]
        elif x==2: mnem=ALU[y]; operands=[REG[z]]
        else:
            if z==0: mnem='RET'; operands=[COND[y]]; flow='conditional'
            elif z==1:
                if not (y&1): mnem='POP'; operands=[RP2[y>>1]]
                elif y==1: mnem='RET'; flow='return'
                elif y==3: mnem='EXX'
                elif y==5: mnem='JP'; operands=['(HL)']; flow='indirect'; indirect=True
                elif y==7: mnem='LD'; operands=['SP,HL']
            elif z==2:
                nn=u16(data,p+1); size=3; mnem='JP'; operands=[COND[y],f'{nn:04X}' if nn is not None else '????']; target=nn; flow='conditional'
            elif z==3:
                if y==0:
                    nn=u16(data,p+1); size=3; mnem='JP'; operands=[f'{nn:04X}' if nn is not None else '????']; target=nn; flow='jump'
                elif y==2: n=u8(data,p+1); size=2; mnem='OUT'; operands=[f'({n:02X})', 'A']
                elif y==3: n=u8(data,p+1); size=2; mnem='IN'; operands=['A',f'({n:02X})']
                elif y==4: mnem='EX'; operands=['(SP),HL']
                elif y==5: mnem='EX'; operands=['DE,HL']
                elif y==6: mnem='DI'
                elif y==7: mnem='EI'
            elif z==4:
                nn=u16(data,p+1); size=3; mnem='CALL'; operands=[COND[y],f'{nn:04X}' if nn is not None else '????']; target=nn; flow='call_cond'
            elif z==5:
                if not (y&1): mnem='PUSH'; operands=[RP2[y>>1]]
                elif y==1:
                    nn=u16(data,p+1); size=3; mnem='CALL'; operands=[f'{nn:04X}' if nn is not None else '????']; target=nn; flow='call'
                else: mnem='PREFIX'; operands=[f'{op:02X}']
            elif z==6:
                n=u8(data,p+1); size=2; mnem=ALU[y]; operands=[f'{n:02X}' if n is not None else '??']
            elif z==7: mnem='RST'; operands=[f'{y*8:02X}']; target=y*8; flow='call'
    # DD/FD prefixes add bytes; for indexed-CB size already includes prefix+CB+disp+op.
    if op==0xCB and prefix: total=extra+size
    elif op==0xED: total=extra+size
    else: total=extra+size
    if off+total>len(data): raise DecodeError('instrução ultrapassa fim da imagem')
    raw=data[off:off+total]
    # Prefixes on control-flow and many non-HL instructions are ignored by hardware;
    # normalize relative target using the full prefixed instruction length.
    if flow in ('conditional','jump') and mnem=='JR' and target is not None:
        pass
    if prefix and mnem not in ('PREFIX','ED'):
        operands=[x.replace('HL',index) if x in ('HL','(HL)','SP,HL','(SP),HL') else x for x in operands]
        # For LD/ALU memory forms DD/FD uses displacement byte, except indexed CB.
        if op==0x36:
            disp=u8(data,p+1); imm=u8(data,p+2)
            if disp is None or imm is None: raise DecodeError('LD (IX/IY+d),n truncado')
            operands=[f'({index}{signed(disp):+d})',f'{imm:02X}']
            total=extra+3; raw=data[off:off+total]
        elif op not in (0xCB,) and ((op>>6)==0 and ((op&7) in (4,5,6) and ((op>>3)&7)==6)):
            disp=u8(data,p+1)
            if disp is None: raise DecodeError('deslocamento indexado truncado')
            operands=[x.replace(f'({index})',f'({index}{signed(disp):+d})') for x in operands]
            total+=1; raw=data[off:off+total]
        elif (op&0xC0)==0x40 and ((op>>3)&7)==6 or (op&0xC0)==0x40 and (op&7)==6 or (op&0xC0)==0x80 and (op&7)==6:
            disp=u8(data,p+1)
            if disp is None: raise DecodeError('deslocamento indexado truncado')
            operands=[x.replace(f'({index})',f'({index}{signed(disp):+d})') for x in operands]
            total+=1; raw=data[off:off+total]
    nextpc=(pc+total)&0xFFFF
    return {'pc':pc,'size':total,'bytes':raw.hex(' ').upper(),'mnemonic':mnem,'operands':operands,
            'flow':flow,'target':target,'indirect':indirect,'next':nextpc}

def parse_image(blob: bytes, origin_override=None):
    # MSX binary header: FE, start LE, end LE (inclusive), entry LE.
    if len(blob)>=7 and blob[0]==0xFE:
        start=u16(blob,1); end=u16(blob,3); entry=u16(blob,5)
        if start is not None and end is not None and end>=start and (end-start+1)==len(blob)-7:
            return blob[7:], (origin_override if origin_override is not None else start), {'format':'MSX_BINARY_FE','header_bytes':7,'declared_start':f'{start:04X}','declared_end_inclusive':f'{end:04X}','header_entry':f'{entry:04X}'}
    return blob, (origin_override if origin_override is not None else 0x8100), {'format':'RAW','header_bytes':0}

def build(data, origin, entries, strlit_addr=0x845F):
    end=origin+len(data); queue=deque(entries); decoded={}; edges=set(); unresolved=[]; failures=[]; inline_data=[]
    while queue:
        pc=queue.popleft()
        if pc in decoded or not (origin<=pc<end): continue
        try: ins=decode(data,pc,origin)
        except DecodeError as e:
            failures.append({'pc':f'{pc:04X}','error':str(e)}); continue
        decoded[pc]=ins; nxt=ins['next']; t=ins['target']; flow=ins['flow']
        def add(dst,kind):
            if dst is None: return
            edges.add((pc,dst,kind))
            if origin<=dst<end and dst not in decoded: queue.append(dst)
        if flow=='next': add(nxt,'fallthrough')
        elif flow=='conditional': add(t,'taken'); add(nxt,'not_taken')
        elif flow=='jump': add(t,'jump')
        elif flow in ('call','call_cond'):
            add(t,'call')
            if flow=='call_cond': add(nxt,'not_taken')
            elif t==strlit_addr:
                # RT_STRLIT consumes [length][payload] immediately after CALL.
                length=u8(data,nxt-origin) if origin<=nxt<end else None
                if length is None or nxt+1+length>end:
                    unresolved.append({'pc':f'{pc:04X}','kind':'invalid_inline_string','return_address':f'{nxt:04X}'})
                else:
                    resume=(nxt+1+length)&0xFFFF
                    inline_data.append({'call_pc':f'{pc:04X}','data_start':f'{nxt:04X}','length':length,'resume':f'{resume:04X}'})
                    add(resume,'inline_data_skip')
            else: add(nxt,'return_continuation')
        elif flow=='indirect': unresolved.append({'pc':f'{pc:04X}','kind':'indirect_jump','instruction':ins['bytes']})
        elif flow in ('return','halt'): pass
    # collisions reveal alternate paths entering the middle of an instruction.
    byte_owner={}
    for pc,ins in decoded.items():
        for a in range(pc,pc+ins['size']):
            if a in byte_owner and byte_owner[a]!=pc:
                unresolved.append({'pc':f'{a:04X}','kind':'overlapping_decode','starts':[f'{byte_owner[a]:04X}',f'{pc:04X}']})
            else: byte_owner[a]=pc
    return {'origin':f'{origin:04X}','end_exclusive':f'{end:04X}','image_bytes':len(data),
            'entries':[f'{x:04X}' for x in entries],'decoded_instructions':len(decoded),
            'instruction_classes':dict(Counter(x['flow'] for x in decoded.values())),
            'instructions':[decoded[x] for x in sorted(decoded)],
            'edges':[{'from':f'{a:04X}','to':f'{b:04X}','kind':k} for a,b,k in sorted(edges)],
            'unresolved':unresolved,'decode_failures':failures,'inline_data':inline_data}

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--bin',type=Path,required=True); ap.add_argument('--origin',type=lambda x:int(x,0),default=None); ap.add_argument('--entry',action='append',default=[]); ap.add_argument('--json',type=Path,required=True); ap.add_argument('--asm',type=Path,required=True)
    a=ap.parse_args(); blob=a.bin.read_bytes(); data,origin,header=parse_image(blob,a.origin); entries=[int(x,0) for x in a.entry] or [int(header['header_entry'],16) if 'header_entry' in header else 0xBAB6,0x9ED2,0x9EF3,0x97D3,0x8A3E,0x8A62]
    r=build(data,origin,entries); r['container_bytes']=len(blob); r['image_header']=header; a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(r,indent=2)+'\n')
    lines=[f"; BN-05 raw Z80 decode | origin={r['origin']} | bytes={r['image_bytes']}",'; Address  bytes                 instruction']
    for x in r['instructions']:
        lines.append(f"{x['pc']:04X}:  {x['bytes']:<22} {x['mnemonic']} {' '.join(x['operands'])}".rstrip())
    a.asm.parent.mkdir(parents=True,exist_ok=True); a.asm.write_text('\n'.join(lines)+'\n')
    print(json.dumps({k:r[k] for k in ('origin','end_exclusive','image_bytes','decoded_instructions','instruction_classes')},indent=2))
if __name__=='__main__': main()
