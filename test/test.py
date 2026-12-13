import re
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw


def parse_poses_header(header_text: str) -> list[dict]:
    # Убираем суффикс 'f' у чисел с плавающей точкой (например, 42.00f -> 42.00)
    cleaned = re.sub(r"(?<![A-Za-z0-9_])([+-]?\d+(?:\.\d+)?)f\b", r"\1", header_text)

    # Находим тело массива POSES = { ... };
    match = re.search(r"POSES\s*(?:\[[^\]]*\])?\s*=\s*\{(.*)\}\s*;", cleaned, re.S)
    if not match:
        raise ValueError("Не удалось найти массив POSES в заголовке.")

    body = match.group(1).strip()

    # Разбиваем позы верхнего уровня: {"name", {{...}}, {{...}}, {x,y}, {x,y}}
    pose_blocks = []
    depth = 0
    start = None
    in_quotes = False
    escape = False

    for i, ch in enumerate(body):
        if escape:
            escape = False
            continue
        if ch == "\\" and in_quotes:
            escape = True
            continue
        if ch == '"':
            in_quotes = not in_quotes
            continue
        if in_quotes:
            continue

        if ch == "{":
            if depth == 0:
                start = i
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0 and start is not None:
                pose_blocks.append(body[start + 1 : i])
                start = None

    poses = []
    for idx, block in enumerate(pose_blocks):
        # Извлекаем имя позы в двойных кавычках
        name_match = re.search(r'"((?:\\.|[^"\\])*)"', block)
        name = name_match.group(1) if name_match else f"pose_{idx}"

        # Достаём все пары чисел (x, y) в порядке следования внутри позы
        pairs_raw = re.findall(
            r"\{\s*([+-]?\d+(?:\.\d+)?)\s*,\s*([+-]?\d+(?:\.\d+)?)\s*\}",
            block,
        )
        coords = [(float(x), float(y)) for x, y in pairs_raw]

        # Ожидаем: npts точек для L, npts точек для R, затем lc и rc (итого 2*npts + 2 пары)
        if len(coords) < 4 or (len(coords) - 2) % 2 != 0:
            raise ValueError(
                f"Неожиданное количество координат ({len(coords)}) в позе '{name}'."
            )

        npts = (len(coords) - 2) // 2
        left_pts = np.array(coords[:npts], dtype=np.float32)
        right_pts = np.array(coords[npts : 2 * npts], dtype=np.float32)
        lc = np.array(coords[2 * npts], dtype=np.float32)
        rc = np.array(coords[2 * npts + 1], dtype=np.float32)

        poses.append(
            {
                "index": idx,
                "name": name,
                "L": left_pts,
                "R": right_pts,
                "lc": lc,
                "rc": rc,
            }
        )

    return poses


def sanitize_filename(name: str) -> str:
    safe = re.sub(r'[\\/*?:"<>|]+', "_", name).strip()
    return safe or "pose"


def render_poses(
    poses: list[dict],
    out_dir: Path,
    size: int = 512,
    padding: int = 40,
    flip_y: bool = True,
    draw_centers: bool = True,
    draw_points: bool = False,
) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)

    # Находим общий масштаб по всем позам, чтобы размер глаз/элементов был сопоставимым
    all_x = []
    all_y = []
    for p in poses:
        pts = np.vstack([p["L"], p["R"]])
        all_x.append(pts[:, 0] + p["lc"][0])
        all_x.append(pts[:, 0] + p["rc"][0])
        all_y.append(pts[:, 1] + p["lc"][1])
        all_y.append(pts[:, 1] + p["rc"][1])

    min_x = min(arr.min() for arr in all_x)
    max_x = max(arr.max() for arr in all_x)
    min_y = min(arr.min() for arr in all_y)
    max_y = max(arr.max() for arr in all_y)

    span_x = max(max_x - min_x, 1e-5)
    span_y = max(max_y - min_y, 1e-5)
    scale = (size - 2 * padding) / max(span_x, span_y)

    cx_world = 0.5 * (min_x + max_x)
    cy_world = 0.5 * (min_y + max_y)
    cx_img = size * 0.5
    cy_img = size * 0.5

    def to_px(pt: np.ndarray) -> tuple[float, float]:
        dx = (pt[0] - cx_world) * scale
        dy = (pt[1] - cy_world) * scale
        if flip_y:
            dy = -dy
        return (cx_img + dx, cy_img + dy)

    for p in poses:
        img = Image.new("RGBA", (size, size), (15, 17, 23, 255))
        draw = ImageDraw.Draw(img)

        for pts, center, stroke_color, fill_color in [
            (p["L"], p["lc"], (90, 200, 255, 255), (35, 95, 140, 140)),
            (p["R"], p["rc"], (255, 155, 90, 255), (140, 75, 35, 140)),
        ]:
            world_pts = pts + center
            poly = [to_px(pt) for pt in world_pts]

            if len(poly) >= 3:
                draw.polygon(poly, fill=fill_color, outline=stroke_color)
                closed = poly + [poly[0]]
                draw.line(closed, fill=stroke_color, width=3, joint="curve")

            if draw_points:
                r = 2.5
                for px, py in poly:
                    draw.ellipse((px - r, py - r, px + r, py + r), fill=(240, 244, 248, 255))

            if draw_centers:
                cpx, cpy = to_px(center)
                cr = 4
                draw.ellipse(
                    (cpx - cr, cpy - cr, cpx + cr, cpy + cr),
                    fill=(255, 255, 255, 255),
                    outline=(0, 0, 0, 255),
                )

        fname = f"{p['index']:02d}_{sanitize_filename(p['name'])}.png"
        img.save(out_dir / fname)


def main() -> None:
    # Укажи путь к своему .h-файлу вместо чтения из строки, если нужно
    header_file = Path("poses.h")
    output_folder = Path("rendered_poses")

    if header_file.exists():
        content = header_file.read_text(encoding="utf-8")
    else:
        raise FileNotFoundError(
            f"Файл {header_file} не найден. Положи заголовок рядом со скриптом или укажи путь в header_file."
        )

    poses = parse_poses_header(content)
    render_poses(
        poses=poses,
        out_dir=output_folder,
        size=512,
        padding=40,
        flip_y=True,       # Поставь False, если ось Y в твоих координатах уже смотрит вниз
        draw_centers=True, # Точки центров lc и rc
        draw_points=False, # Включи True, если нужно видеть все 48 вершины контура
    )
    print(f"Готово! Отрендерено поз: {len(poses)} -> {output_folder.resolve()}")


if __name__ == "__main__":
    main()