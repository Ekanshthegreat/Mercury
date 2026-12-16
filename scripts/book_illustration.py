"""Draw cumulative baseline depth directly from the reference configuration."""
import html


def draw_book(config):
    levels = config['initial_depth_levels']
    quantity = config['initial_level_size']
    spread = config['initial_half_spread']
    svg = ['''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1100 820" role="img" aria-label="Cumulative depth of the baseline initial order book">
<defs>
<linearGradient id="ask-front" x2="1" y2=".2"><stop stop-color="#65707d"/><stop offset="1" stop-color="#3a444f"/></linearGradient>
<linearGradient id="ask-top" x2="1" y2="1"><stop stop-color="#b1bac4"/><stop offset="1" stop-color="#687787"/></linearGradient>
<linearGradient id="bid-top" x2="1" y2="1"><stop stop-color="#677482"/><stop offset="1" stop-color="#34414e"/></linearGradient>
<filter id="book-shadow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="7"/></filter>
</defs>
<path d="M210 452L580 250L950 452L580 655Z" fill="#171c22" fill-opacity=".7" stroke="#4d5b6b" stroke-opacity=".13"/>
<path d="M210 452L580 655L950 452" fill="none" stroke="#657589" stroke-opacity=".13"/>
''']
    # Each rib is a cumulative-depth observation, not an individual order.
    for side in [-1, 1]:
        for index in range(levels - 1, -1, -1):
            depth = index + 1
            x = 580 + side * depth * 32
            y = 610 - depth * 17
            top = y - depth / levels * 235
            width = 21
            tick = side * (spread + index)
            side_name = 'Bid' if side < 0 else 'Ask'
            front = '#252d36' if side < 0 else 'url(#ask-front)'
            edge = '#171e26' if side < 0 else '#303d4a'
            cap = 'url(#bid-top)' if side < 0 else 'url(#ask-top)'
            svg.append(f'<path d="M{x-width} {y}L{x+width} {y}L{x+width+30} {y-18}L{x-width+30} {y-18}Z" fill="#05080c" opacity=".4" filter="url(#book-shadow)"/>')
            svg.append(f'<g class="depth-level" data-tick="{tick}" data-size="{quantity}"><title>{side_name} {tick:+g} ticks: {depth * quantity:,} cumulative shares</title>')
            svg.append(f'<path d="M{x-width} {top}L{x} {top+13}V{y+13}L{x-width} {y}Z" fill="{front}" stroke="#8794a3" stroke-opacity=".32" stroke-width=".6"/>')
            svg.append(f'<path d="M{x} {top+13}L{x+width} {top}V{y}L{x} {y+13}Z" fill="{edge}" stroke="#8794a3" stroke-opacity=".26" stroke-width=".6"/>')
            svg.append(f'<path d="M{x-width} {top}L{x} {top-13}L{x+width} {top}L{x} {top+13}Z" fill="{cap}" stroke="#c0ccd9" stroke-opacity=".4" stroke-width=".6"/>')
            svg.append(f'<path d="M{x-width} {y+1}L{x} {y+14}L{x+width} {y+1}" fill="none" stroke="#9aa7b6" stroke-opacity=".12"/>')
            if depth in [1, levels]:
                svg.append(f'<text x="{x}" y="{y+39}" fill="#697586" font-family="monospace" font-size="11" text-anchor="middle">{tick:+g}</text>')
            svg.append('</g>')
    svg.append('<path d="M580 300V660" stroke="#c2c5c9" stroke-opacity=".12" stroke-dasharray="2 6"/>')
    svg.append('<text x="270" y="180" fill="#858d99" font-family="monospace" font-size="11">BID</text><text x="870" y="180" fill="#a1a7b0" font-family="monospace" font-size="11">ASK</text>')
    svg.append('<path d="M548 665v7h64v-7" fill="none" stroke="#7b838f" stroke-width=".7"/>')
    svg.append(f'<text x="580" y="693" fill="#939ba5" font-family="monospace" font-size="10" text-anchor="middle">{2 * spread:g} tick spread</text>')
    caption = html.escape(f'{levels} levels / {quantity:,} shares per level')
    svg.append(f'<text x="580" y="739" fill="#7b838f" font-family="monospace" font-size="11" text-anchor="middle">{caption}</text></svg>')
    return ''.join(svg)
