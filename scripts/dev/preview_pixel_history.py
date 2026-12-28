"""Validate only compatible pixel comparisons; never read saved images."""
import preview_slider_case


def check_pixels(group, steps, failure, case):
    slider = case['scene'] == preview_slider_case.SCENE
    if len(steps) > (10 if slider else 11) or (slider and 'a_image' in group):
        raise ValueError
    for index, step in enumerate(steps):
        if 'comparison' in step:
            sample = step['comparison']
            if slider and (index != 8 or not preview_slider_case.valid_history(steps)):
                raise ValueError
            if not slider and index not in (6, 8, 9):
                raise ValueError
            if ('tree' not in step or sample['encoding'] != group[step['window'] + '_image']['encoding']
                    or sample['fill'] != (case['expected_fill'] if step['tree']['revision'] else '00FF00')):
                raise ValueError
            if index in (8, 9) and (step['tree']['revision'] != steps[7]['revision']
                                    or step['tree']['frame'] <= steps[7]['frames'][step['window']]):
                raise ValueError
    if failure == 'pixel-mismatch':
        count = steps[-1]['comparison']['mismatched']
        if type(count) is not int or count <= 0:
            raise ValueError
