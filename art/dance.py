"""Key poses traced in screen coordinates from the nose-covering dance."""
STEPS=16
BG='#201931'
INK='#4c2925'
COAT='#d6bba0'
WHITE='#fffefa'

# Horizontal travel, vertical travel, head angle, planted foot pose, tail pose.
KEYS=[
    (0,-2,3,0,3),(-14,-1,2,1,3),(-26,1,1,2,2),(-30,4,0,3,1),
    (-30,5,0,3,0),(-29,3,-2,4,0),(-24,0,-3,4,0),(-12,-2,-3,1,-3),
    (0,-2,-3,0,-3),(14,-1,-2,-1,-3),(26,1,-1,-2,-2),(30,4,0,-3,-1),
    (30,5,0,-3,0),(29,3,2,-4,0),(24,0,3,-4,0),(12,-2,3,-1,3)]
# Absolute floor contacts and silhouette of the weight-bearing leg.
FEET=[
    'C-85 232 -111 269 -86 289 Q-79 298 -96 318 Q-108 342 -82 335 Q-20 309 78 338 Q111 347 97 321 Q79 296 83 279 Q88 242 85 194',
    'C-85 226 -111 263 -92 314 Q-92 342 -75 332 Q-23 305 52 331 Q78 342 72 315 Q68 267 71 194',
    'C-113 213 -122 269 -108 319 Q-107 344 -90 331 Q-31 303 14 326 Q42 335 40 312 Q54 254 59 194',
    'C-118 228 -119 277 -110 317 Q-107 347 -91 334 Q-35 307 -15 333 Q-4 346 12 332 Q66 289 55 194',
    'C-103 226 -124 280 -109 327 Q-106 343 -88 332 Q-15 293 12 321 Q24 338 40 309 Q71 256 61 194']
# The free paw has three shapes: by the eye, curled, and sweeping across the chest.
FAN=[
    'M41 224 C27 211 35 203 29 191 C14 169 29 159 45 163 Q62 164 69 192',
    'M41 226 C20 218 6 205 13 187 Q17 172 35 175 Q51 176 46 193 L34 196 M46 193 L56 194',
    'M42 228 Q25 224 0 197 C-10 186 -2 176 13 177 C33 177 31 198 58 199']
TAIL=['','M36 277 Q40 310 70 304 L65 318 Q35 323 27 310',
      'M34 274 Q53 295 87 289 Q102 302 83 319 Q56 315 34 308',
      'M60 277 Q102 300 125 274 Q133 267 136 283 Q160 282 148 310 Q125 332 68 313']

def scene(frame,energy):
    idx=frame%STEPS
    x,y,angle,foot,tail=KEYS[idx]
    if energy==0:
        idx=(0,1,2,1,0,15,14,15)[frame//2]
        x,y,angle,foot,tail=KEYS[idx]
    if energy==1 and abs(foot)>=3:
        x,y,angle,foot,tail=KEYS[2 if x<0 else 10]
    fan=(1,0,1,2)[(frame//2 if energy==0 else frame)%4]
    sign=-1 if foot<0 else 1
    tx=-1 if tail<0 else 1
    def path(d,fill='none',stroke=INK,w=11):
        return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{w}"/>'
    def group(t,s):
        return f'<g transform="{t}">{s}</g>'
    def head(s):
        return group(f'translate({x} {y}) rotate({angle} 0 143)',s)
    def flank(s):
        return group(f'scale({sign} 1)',s)
    def behind(s):
        return group(f'scale({tx} 1)',s)
    crown='M-135 143 L-99 102 Q-82 62 -65 47 Q-52 34 -36 65 L42 66 Q86 29 89 51 L91 84 L134 141'
    jaw='L118 193 L-120 193Z'
    feet=f'M{sign*x-85} 191 '+FEET[abs(foot)]
    parts=[f'<svg xmlns="http://www.w3.org/2000/svg" width="220" height="184" viewBox="0 0 440 368"><rect width="440" height="368" fill="{BG}"/>',
           '<g transform="translate(220 -1)" stroke-linejoin="round" stroke-linecap="round">']
    parts.append('<ellipse cx="0" cy="347" rx="100" ry="6" fill="#3b2b4c"/>')
    if tail:
        t=TAIL[abs(tail)]
        parts.append(behind(path(t,COAT,WHITE,20)+path(t,COAT)))
    parts.append(flank(path(feet,WHITE,WHITE,20)))
    parts.append(head(path(crown+jaw,COAT,WHITE,20)))
    parts.append(head(path(crown+jaw,COAT,'none')))
    parts.append(flank(path(feet,WHITE)))
    blaze='M-84 201 Q-53 196 -27 124 Q-5 70 24 108 Q45 157 83 194 L77 211 L-81 211Z'
    parts.append(head(path(blaze,WHITE,'none')))
    parts.append(head(path(crown+' M-126 159l-9 13 M-115 179l-5 13 34 3 M126 157l8 11 M115 179l5 14 -36 1')))
    parts.append(head(path('M-39 118l-1 33 M39 117l1 33','none','#2754a1',16)))
    cover='M-77 193 Q-51 142 -18 137 C-2 129 12 147 -2 155 Q-27 166 -46 217'
    parts.append(head(path(cover,WHITE)))
    parts.append(head(path(FAN[fan],WHITE)))
    parts.append('</g></svg>')
    return ''.join(parts)
