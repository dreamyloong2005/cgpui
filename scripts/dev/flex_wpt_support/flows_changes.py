"""Translate complete, recognized mutation programs to retained layout phases."""
from copy import deepcopy
import re

_DIRECTION = (
    'varcontainer=document.getElementById("flex_container");'
    'vardirection_text=document.getElementById("current_direction");'
    'varbaseClass="flex-container";varclassPrefix="flex-direction-";'
    'functionchange_direction(direction){container.className=baseClass+classPrefix+direction;'
    'notify(direction);}functionnotify(direction){direction_text.innerHTML=direction;}')
_APPEND = (
    'for(variinids){varnew_element=document.createElement("div")'
    'new_element.className="flex-item";new_element.innerHTML="new";'
    'varcontainer=document.getElementById(ids[i]);container.appendChild(new_element);}')


def phases(test):
    if not test.scripts:
        return [test]
    script, = test.scripts
    source = "".join(script.split())
    states = [deepcopy(test.roots)]
    if source.startswith(_DIRECTION):
        root, = test.roots
        if ('"flex-container "' not in script or root["attrs"].get("id") != "flex_container"
                or not test.current_direction):
            raise ValueError("unexpected direction mutation target")
        sequence = source[len(_DIRECTION):]
        while sequence:
            call = re.match(r'change_direction\("([\w-]+)"\);', sequence)
            if not call:
                raise ValueError("unexpected direction operation")
            sequence = sequence[call.end():]
            root["attrs"]["class"] = "flex-container flex-direction-" + call[1]
            test.headings[-1] = call[1]
            states.append(deepcopy(test.roots))
    elif source.endswith(_APPEND):
        ids = [n["attrs"]["id"] for n in test.roots]
        if source[:-len(_APPEND)] != "varids=[" + ",".join(map(repr, ids)) + "];":
            raise ValueError("unexpected append targets")
        for root in test.roots:
            root["children"].append(dict(tag="div", attrs={"class": "flex-item"},
                                         children=[], text="new", separator=False))
        states.append(test.roots)
    elif change := re.fullmatch(r'document\.body\.offsetHeight;document\.getElementById\("([\w-]+)"\)'
                                r'\.style\.width="(\d+px)";', source):
        root, = test.roots
        if root["attrs"].get("id") != change[1]:
            raise ValueError("unexpected width mutation target")
        root["attrs"]["style"] = root["attrs"].get("style", "") + "; width:" + change[2]
        states.append(test.roots)
    elif change := re.fullmatch(r'(\w+)\.offsetHeight;\1\.style\.width="(\d+px)";', source):
        root, = test.roots
        if root["attrs"] != {"id": change[1]}:
            raise ValueError("unexpected named resize")
        root["attrs"]["style"] = "width:" + change[2]
        states.append(test.roots)
    else:
        raise ValueError("unmodeled panel mutation")
    result = []
    for roots in states:
        doc = deepcopy(test)
        doc.roots = roots
        result.append(doc)
    return result
