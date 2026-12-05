"""Draw cumulative baseline depth directly from the reference configuration."""
import html


def draw_book(config):
    levels = config['initial_depth_levels']
    quantity = config['initial_level_size']
    spread = config['initial_half_spread']
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1100 820" role="img" aria-label="Cumulative depth of the baseline initial order book"><defs><linearGradient id="metal" x2="1" y2="1"><stop stop-color="#777d85"/><stop offset="1" stop-color="#20242a"/></linearGradient></defs>']
    # Each rib is one cumulative depth observation, not an individual order.
    for side in [-1, 1]:
        for index in range(levels - 1, -1, -1):
            depth = index + 1
            x = 580 + side * depth * 32
            y = 610 - depth * 17
            height = depth / levels * 235
            width = 21
            top = y - height
            face = '#252a30' if side == -1 else 'url(#metal)'
            tick = side * (spread + index)
            side_name = 'Bid' if side < 0 else 'Ask'
            svg.append(f'<g class="depth-level"><title>{side_name} {tick:+g} ticks: {depth * quantity:,} cumulative shares</title>')
            svg.append(f'<path d="M{x-width} {y}V{top}L{x} {top-13}L{x+width} {top}V{y}L{x} {y+13}Z" fill="{face}" stroke="#777e88" stroke-width=".6"/>')
            svg.append(f'<path d="M{x-width} {top}L{x} {top+13}L{x+width} {top}M{x} {top+13}V{y+13}" fill="none" stroke="#c2c5c9" stroke-opacity=".32" stroke-width=".6"/>')
            svg.append(f'<path d="M{x-width} {y+1}L{x} {y+14}L{x+width} {y+1}" fill="none" stroke="#9aa0aa" stroke-opacity=".2"/>')
            if depth in [1, levels]:
                tick = side * (spread + index)
                label = f'{tick:+g}'
                svg.append(f'<text x="{x}" y="{y+39}" fill="#555c67" font-family="monospace" font-size="11" text-anchor="middle">{label}</text>')
            svg.append('</g>')
    svg.append('<path d="M580 300V660" stroke="#c2c5c9" stroke-opacity=".15" stroke-dasharray="2 6"/>')
    svg.append('<text x="270" y="180" fill="#858d99" font-family="monospace" font-size="11">BID</text><text x="870" y="180" fill="#a1a7b0" font-family="monospace" font-size="11">ASK</text>')
    svg.append(f'<path d="M548 665v7h64v-7" fill="none" stroke="#7b838f" stroke-width=".7"/>')
    svg.append(f'<text x="580" y="693" fill="#939ba5" font-family="monospace" font-size="10" text-anchor="middle">{2 * spread:g} tick spread</text>')
    caption = html.escape(f'{levels} levels / {quantity:,} shares per level')
    svg.append(f'<text x="580" y="739" fill="#7b838f" font-family="monospace" font-size="11" text-anchor="middle">{caption}</text></svg>')
    return ''.join(svg)
