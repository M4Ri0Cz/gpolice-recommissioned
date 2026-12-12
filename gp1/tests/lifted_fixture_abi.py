"""Express a frozen pre-local-register lifted body in the current emitter ABI."""
import re


def update_archived_body(body, entry):
    marker = f'    RECOMP_ENTER(0x{entry:08X}u);\n'
    if body.count(marker) != 1 or not body.endswith('\n}'):
        raise ValueError(f'Unexpected archived body layout at {entry:08X}')
    body = body.replace(marker, marker + '    RECOMP_REGS_LOCALS\n')
    body = re.sub(r'\breturn;', 'RECOMP_RETURN();', body)
    return body[:-1] + '    RECOMP_REGS_OUT();\n}'


def archived_body_from_current(body, entry):
    """Accept only the exact, reversible Beta2 emitter ABI transformation."""
    marker = f'    RECOMP_ENTER(0x{entry:08X}u);\n'
    current = marker + '    RECOMP_REGS_LOCALS\n'
    tail = '    RECOMP_REGS_OUT();\n}'
    if body.count(current) != 1 or not body.endswith(tail):
        raise ValueError(f'Unexpected current body layout at {entry:08X}')
    archived = body.replace(current, marker)
    archived = archived[:-len(tail)] + '}'
    archived = archived.replace('RECOMP_RETURN();', 'return;')
    if update_archived_body(archived, entry) != body:
        raise ValueError(f'Non-reversible emitter change at {entry:08X}')
    return archived
