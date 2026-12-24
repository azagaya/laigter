/*
 * Laigter: an automatic map generator for lighting effects.
 * Copyright (C) 2019  Pablo Ivan Fonovich
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 * Contact: azagaya.games@gmail.com
 */

#include "image_processor.h"

#include <cmath>

#include <QApplication>
#include <QtConcurrent/QtConcurrent>

using namespace cimg_library;

int ImageProcessor::global_id = 0;

void SetAlphaChannel(const QImage &src, QImage &dst)
{
  for (int y = 0; y < dst.height(); ++y) {
    const QRgb *srcLine = reinterpret_cast<const QRgb *>(src.constScanLine(y));
    uchar *destLine = dst.scanLine(y);
    for (int x = 0; x < src.width(); ++x) {
      destLine[x] = qAlpha(srcLine[x]);
    }
  }
}

ImageProcessor::ImageProcessor(QObject *parent) : QObject(parent)
{
  id = global_id;
  global_id++;
  position = offset = QVector3D(0, 0, 0);
  zoom = 1.0;
  selected = false;
  normal_bisel_depth = 100;
  normal_bisel_distance = 60;
  normal_depth = 250;
  normal_blur_radius = 6;
  normal_bisel_blur_radius = 10;
  gradient_end = 1;
  normal_bisel_soft = true;
  normalInvertX = normalInvertY = normalInvertZ = 1;
  tileable = false;
  tileX = false;
  tileY = false;
  busy = false;
  parallax_max = 140;
  parallax_min = 0;
  parallax_invert = false;
  parallax_focus = 2;
  parallax_soft = 3;
  parallax_quantization = 1;
  parallax_type = ParallaxType::Binary;
  parallax_brightness = 0;
  parallax_contrast = 1;
  parallax_erode_dilate = 1;
  specular_blur = 3;
  specular_bright = 0;
  specular_contrast = 1;
  specular_thresh = 127;
  specular_invert = false;
  occlusion_blur = 3;
  occlusion_bright = 16;
  occlusion_contrast = 1;
  occlusion_thresh = 1;
  occlusion_invert = false;
  occlusion_distance_mode = true;
  occlusion_distance = 10;
  settings.tileable = &tileable;
  settings.gradient_end = &gradient_end;
  settings.parallax_max = &parallax_max;
  settings.parallax_min = &parallax_min;
  settings.parallax_soft = &parallax_soft;
  settings.parallax_type = &parallax_type;
  settings.parallax_focus = &parallax_focus;
  settings.parallax_invert = &parallax_invert;
  settings.parallax_contrast = &parallax_contrast;
  settings.parallax_brightness = &parallax_brightness;
  settings.parallax_erode_dilate = &parallax_erode_dilate;
  settings.parallax_quantization = &parallax_quantization;
  settings.normal_depth = &normal_depth;
  settings.normalInvertX = &normalInvertX;
  settings.normalInvertY = &normalInvertY;
  settings.normalInvertZ = &normalInvertZ;
  settings.normal_bisel_soft = &normal_bisel_soft;
  settings.normal_bisel_depth = &normal_bisel_depth;
  settings.normal_blur_radius = &normal_blur_radius;
  settings.normal_bisel_distance = &normal_bisel_distance;
  settings.normal_bisel_blur_radius = &normal_bisel_blur_radius;
  settings.specular_blur = &specular_blur;
  settings.specular_bright = &specular_bright;
  settings.specular_invert = &specular_invert;
  settings.specular_thresh = &specular_thresh;
  settings.specular_contrast = &specular_contrast;
  settings.occlusion_blur = &occlusion_blur;
  settings.occlusion_bright = &occlusion_bright;
  settings.occlusion_invert = &occlusion_invert;
  settings.occlusion_thresh = &occlusion_thresh;
  settings.occlusion_contrast = &occlusion_contrast;
  settings.occlusion_distance = &occlusion_distance;
  settings.occlusion_distance_mode = &occlusion_distance_mode;
  settings.lightList = &lightList;
  settings.useNormalAlpha = &useNormalAlpha;
  settings.useOcclusionAlpha = &useOcclusionAlpha;
  settings.useSpecularAlpha = &useSpecularAlpha;
  settings.useParallaxAlpha = &useParallaxAlpha;
  is_parallax = false;
  connected = false;
  customSpecularMap = false;
  customHeightMap = false;
  normal_counter = parallax_counter = specular_counter = occlussion_counter = 0;

  connect(&animation, SIGNAL(timeout()), this, SLOT(next_frame()));
  connect(&recalculate_timer, SIGNAL(timeout()), this, SLOT(recalculate()));

  animation.setInterval(80);
  animation.setSingleShot(false);

  recalculate_timer.setInterval(40);
  recalculate_timer.setSingleShot(false);

  QVector<float> new_vertices;
  for (int i = 0; i < 20; i++)
    new_vertices.append(current_vertices[i]);
  vertices.append(new_vertices);

  animation_list.append(Animation("Default"));
  current_animation = getAnimation("Default");
}

int ImageProcessor::loadImage(QString fileName, QImage image, QString basePath)
{
  m_fileName = fileName;
  QFileInfo info(fileName);
  if (basePath == "")
  {
    m_absolute_path = info.absolutePath();
  }
  else
  {
    m_absolute_path = basePath;
  }
  texture = image;
  last_texture = image;
  sprite.set_image(TextureTypes::Diffuse, image);
  sprite.set_image(TextureTypes::Heightmap, image);
  sprite.set_image(TextureTypes::SpecularBase, image);
  sprite.set_image(TextureTypes::OcclussionBase, image);
  QImage n(3 * image.size(), QImage::Format_RGBA8888_Premultiplied);
  n.fill(0);
  sprite.set_image(TextureTypes::Neighbours, n);
  n = QImage(image.width(), image.height(),
             QImage::Format_RGBA8888_Premultiplied);
  n.fill(0);
  sprite.set_image(TextureTypes::NormalOverlay, n);
  sprite.set_image(TextureTypes::HeightmapOverlay, n);
  sprite.set_image(TextureTypes::SpecularOverlay, n);
  sprite.set_image(TextureTypes::ParallaxOverlay, n);
  sprite.set_image(TextureTypes::OcclussionOverlay, n);
  sprite.set_image(TextureTypes::TextureOverlay, n);
  specular_overlay_used = parallax_overlay_used = occlussion_overlay_used = false;
  heightmap_overlay_changed = true;
  sprite.fileName = fileName;
  set_current_frame_id(0);
  get_normal_overlay();

  if (!customHeightMap)
  {
    fill_neighbours(fileName, image);
  }

  recalculate_timer.start();
  return 0;
}

void ImageProcessor::set_current_heightmap(int id)
{

 // if (id == current_heightmap_id) return;

  current_heightmap_id = id;


  if (tileable)
    sprite.get_image(TextureTypes::Neighbours, &heightmap);
  else
    sprite.get_image(TextureTypes::Heightmap, &heightmap);

  current_heightmap = QImage2CImg(heightmap.convertToFormat(QImage::Format_RGBA8888));
  m_gray = QImage2CImg(heightmap.convertToFormat(QImage::Format_Grayscale8));
}

void ImageProcessor::calculate()
{
  set_current_heightmap(current_frame_id);
  if (has_normal || has_parallax) calculate_distance();
  calculate_heightmap();
  if (has_normal) generate_normal_map();
  if (has_parallax) calculate_parallax();
  if (has_specular) calculate_specular();
  if (has_occlusion) calculate_occlusion();
}

void ImageProcessor::recalculate()
{
  if (normal_counter > 0 && normal_mutex.tryLock())
  {

    normal_mutex.unlock();
    bool updateEnhance = enhance_requested, updateBump = bump_requested, updateDistance = distance_requested;
    QRect rect = rect_requested;
    /* Named captures, [=] taking this along is deprecated in c++20 */
    (void)QtConcurrent::run([this, updateEnhance, updateBump, updateDistance, rect]()
                            { this->generate_normal_map(updateEnhance, updateBump, updateDistance, rect); });
    enhance_requested = bump_requested = distance_requested = false;
    rect_requested = QRect(0, 0, 0, 0);
    normal_counter = 0;
  }
  if (specular_counter > 0)
  {
    (void)QtConcurrent::run([this](){this->calculate_specular();});
    specular_counter = 0;
  }
  if (parallax_counter > 0)
  {
    (void)QtConcurrent::run([this](){this->calculate_parallax();});
    parallax_counter = 0;
  }
  if (occlussion_counter > 0)
  {
    (void)QtConcurrent::run([this](){this->calculate_occlusion();});
    occlussion_counter = 0;
  }
}

void ImageProcessor::calculate_parallax()
{
  if (!parallax_mutex.tryLock())
  {
    parallax_counter = 1;
    return;
  }

  // An untouched overlay adds nothing, and just fetching it copies
  // the whole image
  CImg<float> ov_value, alpha;
  bool has_overlay = false;
  if (parallax_overlay_used)
  {
    QImage ovi = get_parallax_overlay();
    has_overlay = overlay_channels(ovi, &ov_value, &alpha);
  }

  current_parallax = modify_parallax();

  if (tileable)
  {

    QSize s = sprite.size();
    current_parallax.crop(s.width(), s.height(), 2 * s.width() - 1, 2 * s.height() - 1);
  }

  if (has_overlay)
    current_parallax = (current_parallax.mul(1.0 - alpha) + ov_value).cut(0.0, 255.0);

  parallax_ready.lock();
  sprite.set_image(TextureTypes::Parallax, CImg2QImage(current_parallax));

  parallax_ready.unlock();

  processed();
  parallax_mutex.unlock();
}

void ImageProcessor::calculate_specular()
{
  if (!specular_mutex.tryLock())
  {
    specular_counter = 1;
    return;
  }

  current_specular = modify_specular();
  // An untouched overlay adds nothing, and just fetching it copies
  // the whole image
  CImg<float> ov_value, alpha;
  bool has_overlay = false;
  if (specular_overlay_used)
  {
    QImage ovi = get_specular_overlay();
    has_overlay = overlay_channels(ovi, &ov_value, &alpha);
  }

  if (tileable)
  {
    QSize s = sprite.size();
    current_specular.crop(s.width(), s.height(), 2 * s.width() - 1, 2 * s.height() - 1);
  }

  if (has_overlay)
    current_specular = (current_specular.mul(1.0 - alpha) + ov_value).cut(0.0, 255.0);

  specular_ready.lock();
  sprite.set_image(TextureTypes::Specular, CImg2QImage(current_specular));
  specular_ready.unlock();

  processed();
  specular_mutex.unlock();
}

void ImageProcessor::calculate_occlusion()
{
  if (!occlusion_mutex.tryLock())
  {
    occlussion_counter = 1;
    return;
  }
  current_occlusion = modify_occlusion();
  // An untouched overlay adds nothing, and just fetching it copies
  // the whole image
  CImg<float> ov_value, alpha;
  bool has_overlay = false;
  if (occlussion_overlay_used)
  {
    QImage ovi = get_occlusion_overlay();
    has_overlay = overlay_channels(ovi, &ov_value, &alpha);
  }

  /* TODO IMPORTANT make occlussion tileable */
  QSize s = sprite.size();
  if (tileable)
  {
    current_occlusion.crop(s.width(), s.height(), 2 * s.width() - 1, 2 * s.height() - 1);
  }

  if (has_overlay)
    current_occlusion = (current_occlusion.mul(1.0 - alpha) + ov_value).cut(0.0, 255.0);
  occlussion_ready.lock();
  sprite.set_image(TextureTypes::Occlussion, CImg2QImage(current_occlusion));
  occlussion_ready.unlock();
  processed();
  occlusion_mutex.unlock();
}

void ImageProcessor::calculate_heightmap()
{
  /* Implement this ? */
}

int ImageProcessor::fill_neighbours(QString fileName, QImage image)
{
  QSize s = sprite.size();
  image = image.scaled(s);

  for (int x = 0; x < 3; x++)
  {
    for (int y = 0; y < 3; y++)
      set_neighbour_image(fileName, image, x, y);
  }

  calculate();

  return 0;
}

void ImageProcessor::reset_neighbours()
{
  tile_neighbours.clear();
  QImage diffuse;
  QImage neighbours;
  sprite.get_image(TextureTypes::Neighbours, &neighbours);
  sprite.get_image(TextureTypes::Diffuse, &diffuse);
  float w = (float)texture.width() / h_frames;
  float h = (float)texture.height() / v_frames;
  QRect neighbor_rect(0, 0, w, h);
  QPainter p(&neighbours);
  p.setCompositionMode(QPainter::CompositionMode_Source);
  int base_top = 0, base_left = 0;

  neighbours.fill(Qt::transparent);
  for (int i = 0; i < h_frames; i++)
  {
    base_left = i * w * 3;
    for (int j = 0; j < v_frames; j++)
    {
      base_top = j * h * 3;
      neighbor_rect.moveLeft(base_left);
      neighbor_rect.moveTop(base_top);
      for (int x = -1; x <= 1; x++)
      {
        for (int y = -1; y <= 1; y++)
        {
          QImage neighbour = getFrameImage(i + x, j + y);
          p.drawImage(neighbor_rect, neighbour);
          neighbor_rect.moveTop(neighbor_rect.top() + h);
        }
        neighbor_rect.moveTop(base_top);
        neighbor_rect.moveLeft(neighbor_rect.left() + w);
      }
    }
  }

  sprite.set_image(TextureTypes::Neighbours, neighbours);
}

int ImageProcessor::empty_neighbour(int x, int y)
{
  QImage image(sprite.size(), QImage::Format_RGBA64_Premultiplied);
  image.fill(0);
  set_neighbour_image("", image, x, y);

  return 0;
}

int ImageProcessor::set_neighbour_image(QString fileName, QImage image, int x,
                                        int y)
{
  QImage neighbours;
  sprite.get_image(TextureTypes::Neighbours, &neighbours);
  QSize s = sprite.size();
  sprite.neighbours_paths[x][y] = fileName;
  int aleft = x * s.width();
  int atop = y * s.height();
  QRect r(aleft, atop, s.width(), s.height());
  QPainter p(&neighbours);
  p.setCompositionMode(QPainter::CompositionMode_Source);
  p.drawImage(r, image);
  sprite.set_image(TextureTypes::Neighbours, neighbours);

  return 0;
}

int ImageProcessor::set_neighbour_image(QImage image, int x,
                                        int y)
{
  QImage neighbours;
  sprite.get_image(TextureTypes::Neighbours, &neighbours);

  QSize s = sprite.size();
  s.setHeight(s.height() / v_frames);
  s.setWidth(s.width() / h_frames);

  int cx, cy;
  getFramePosition(current_frame_id, cx, cy);

  cx = x + cx * 3;
  cy = cy * 3 + y;

  cx *= s.width();
  cy *= s.height();
  QRect r(cx, cy, s.width(), s.height());

  QPainter p(&neighbours);
  p.setCompositionMode(QPainter::CompositionMode_Source);
  p.drawImage(r, image);
  sprite.set_image(TextureTypes::Neighbours, neighbours);

  return 0;
}

QImage ImageProcessor::get_neighbour(int x, int y)
{
  QImage neighbours;
  sprite.get_image(TextureTypes::Neighbours, &neighbours);
  QSize s = sprite.size();
  s.setHeight(s.height() / v_frames);
  s.setWidth(s.width() / h_frames);

  int cx, cy;
  getFramePosition(current_frame_id, cx, cy);

  cx = x + cx * 3;
  cy = cy * 3 + y;

  cx *= s.width();
  cy *= s.height();
  QRect r(cx, cy, s.width(), s.height());
  QImage p = neighbours.copy(r);

  return p;
}

QString ImageProcessor::get_specular_path()
{
  return sprite.specularPath;
}

QString ImageProcessor::get_heightmap_path()
{
  return sprite.heightmapPath;
}

int ImageProcessor::loadSpecularMap(QString fileName, QImage specular)
{
  if (fileName == m_fileName)
  {
    sprite.specularPath = "";
    customSpecularMap = false;
  }
  else
  {
    sprite.specularPath = fileName;
    customSpecularMap = true;
  }

  QSize s = sprite.size();
  specular = specular.scaled(s.width(), s.height());
  sprite.set_image(TextureTypes::SpecularBase, specular);
  calculate();

  return 0;
}

int ImageProcessor::loadHeightMap(QString fileName, QImage height)
{
  if (fileName == m_fileName)
  {
    sprite.heightmapPath = "";
    customHeightMap = false;
  }
  else
  {
    sprite.heightmapPath = fileName;
    customHeightMap = true;
  }

  QSize s = sprite.size();
  height = height.scaled(s.width(), s.height());
  sprite.set_image(TextureTypes::Heightmap, height);
  calculate();

  return 0;
}

void ImageProcessor::calculate_gradient() {}

void ImageProcessor::calculate_texture()
{
  sprite.get_image(TextureTypes::Diffuse, &texture);
  QPainter p(&texture);
  QImage overlay;
  sprite.get_image(TextureTypes::TextureOverlay, &overlay);
  p.drawImage(QPoint(0, 0), overlay);
}

void ImageProcessor::calculate_distance()
{
  m_distance = QImage2CImg(heightmap.convertToFormat(QImage::Format_RGBA8888));
  m_distance.channel(3).threshold(0.1) * 255.0f;
  cimg_for_borderXY(m_distance, x, y, 1) m_distance(x, y) = 0.0;
  m_distance.distance(0.0f);

  m_distance *= 1;
}

void ImageProcessor::set_normal_invert_x(bool invert)
{
  normalInvertX = -invert * 2 + 1;
  bump_requested = enhance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_name(QString name) { m_name = name; }

QString ImageProcessor::get_name() { return m_name; }

void ImageProcessor::set_normal_invert_y(bool invert)
{
  normalInvertY = -invert * 2 + 1;
  bump_requested = enhance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_invert_z(bool invert)
{
  normalInvertZ = -invert * 2 + 1;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_depth(int depth)
{
  normal_depth = depth;
  enhance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_bisel_soft(bool soft)
{
  normal_bisel_soft = soft;
  bump_requested = distance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_blur_radius(int radius)
{
  normal_blur_radius = radius;
  enhance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_bisel_depth(int depth)
{
  normal_bisel_depth = depth;
  bump_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_normal_bisel_distance(int distance)
{
  normal_bisel_distance = distance;
  bump_requested = distance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::set_tileable(bool t)
{
  tileable = t;
  update_tileable = bump_requested = enhance_requested = distance_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

bool ImageProcessor::get_tileable() { return tileable; }

CImg<float> ImageProcessor::modify_distance()
{
  CImg<float> dist(m_distance);

  if (normal_bisel_distance != 0)
  {
    dist *= 255.0 / normal_bisel_distance;
  }
  else
  {
    dist.threshold(0.1f) * 255.0;
  }

  dist.cut(0, 255);
  if (normal_bisel_soft)
  {
    dist = (1.0 - (dist / 255.0 - 1).pow(2)).sqrt() * 255.0;
  }
  return dist;
}

CImg<float> ImageProcessor::modify_occlusion()
{
  QMutexLocker locker(&heightmap_mutex);
  set_current_heightmap(current_frame_id);

  CImg<float> occ(QImage2CImg(heightmap.convertToFormat(QImage::Format_Grayscale8)));
  if (occlusion_invert)
  {
    occ = 255.0f - occ;
  }
  if (occlusion_distance_mode)
  {
    occ.threshold(occlusion_thresh) * 255.0;

    if (occlusion_distance != 0)
    {
      occ.distance(0.0);
      occ *= 255.0 / occlusion_distance;
    }
    occ.cut(0, 255);
    occ = (1.0 - (occ / 255.0 - 1).pow(2)).sqrt() * 255.0;
  }

  occ = occlusion_contrast * occ + occlusion_thresh * (1 - occlusion_contrast);
  occ += occlusion_bright;
  occ.cut(0, 255);
  occ = occ.blur(occlusion_blur);
  return occ;
}

CImg<float> ImageProcessor::modify_parallax()
{
  QMutexLocker locker(&heightmap_mutex);
  set_current_heightmap(current_frame_id);

  CImg<float> par(QImage2CImg(heightmap.convertToFormat(QImage::Format_Grayscale8)));
  CImg<float> dist = modify_distance();
  switch (parallax_type)
  {
    case ParallaxType::Binary:
    {
      par.blur(parallax_focus);
      par.threshold(parallax_max).normalize(0, 255);
      par -= parallax_min;

      if (!parallax_invert)
      {
        par = 255.0 - par;
      }

      if (parallax_erode_dilate > 0)
      {
        par.dilate(parallax_erode_dilate, parallax_erode_dilate);
      }
      else
      {
        par.erode(-parallax_erode_dilate, -parallax_erode_dilate);
      }

      par.blur(parallax_soft);
      break;
    }
    case ParallaxType::HeightMap:
    {
      par = (par + dist - 1) / 2.0 + 0.5;
      par = parallax_contrast * par + parallax_max * (1 - parallax_contrast);
      par += parallax_brightness;
      par.blur(parallax_soft);
      if (parallax_invert)
      {
        par = 255.0 - par;
      }
      break;
    }
    case ParallaxType::Intervals:
    {
      break;
    }
    case ParallaxType::Quantization:
    {
      //TODO: Important, check if i can do it now with CImg
      break;
    }
  }
  par.cut(0, 255);
  return par;
}

CImg<float> ImageProcessor::modify_specular()
{
  if (tileable)
    sprite.get_image(TextureTypes::Neighbours, &specular);
  else
    sprite.get_image(TextureTypes::SpecularBase, &specular);
  specular = specular.convertToFormat(QImage::Format_Grayscale8);
  CImg<uchar> img = QImage2CImg(specular);
  CImg<float> img_float(img);
  img_float = specular_contrast * img_float + specular_thresh * (1 - specular_contrast);
  img_float += specular_bright;
  img_float.cut(0, 255);

  img_float.blur(specular_blur);

  if (specular_invert)
  {
    img_float = 255.0 - img_float;
  }

  return img_float;
}

void ImageProcessor::set_normal_bisel_blur_radius(int radius)
{
  normal_bisel_blur_radius = radius;
  bump_requested = true;
  rect_requested = QRect(0, 0, 0, 0);
  normal_counter = 1;
}

void ImageProcessor::generate_normal_map(bool updateEnhance, bool updateBump, bool updateDistance, QRect rect)
{
  if (!normal_mutex.tryLock())
  {
    normal_counter = 1;
    enhance_requested = bump_requested = distance_requested = true;
    rect_requested = rect_requested.united(rect);
    return;
  }
  QMutexLocker hlocker(&heightmap_mutex);
  /* Calculate rects to update */
  QList<QRect> rlist;
  bool diagonal = true;
  if (rect != QRect(0, 0, 0, 0))
  {
    // Adjust for 1px blur
    rect.adjust(0, 0, 1, 1);
    rlist.append(rect.intersected(texture.rect()));

    rect.moveTo(WrapCoordinate(rect.left(), texture.width()),
                WrapCoordinate(rect.top(), texture.height()));

    if (!rlist.contains(rect))
      rlist.append(rect.intersected(texture.rect()));

    if (rect.right() > texture.rect().right() && tileX)
      rlist.prepend(
          QRect(0, rect.top(), WrapCoordinate(rect.right(), texture.width()), rect.height())
              .intersected(texture.rect()));
    else
      diagonal = false;

    if (rect.bottom() > texture.rect().bottom() && tileY)
      rlist.append(QRect(rect.left(), 0, rect.width(),
                         WrapCoordinate(rect.bottom(), texture.height()))
                       .intersected(texture.rect()));
    else
      diagonal = false;

    if (diagonal)
      rlist.append(QRect(0, 0, WrapCoordinate(rect.right(), texture.width()),
                         WrapCoordinate(rect.bottom(), texture.height()))
                       .intersected(texture.rect()));

    rlist.removeAll(QRect(0, 0, 0, 0));
  }
  if (rlist.count() == 0)
    rlist.append(QRect(0, 0, 0, 0));

  /* Nothing but painting on the height overlay changes this one, and it is a
   * gradient and a blur over the whole image, so keep the last result. The
   * size is checked too, since going tileable or splitting frames resizes the
   * sprite without touching the overlay */
  QSize sprite_size = sprite.size();
  bool needs_height_ov = heightmap_overlay_changed || m_height_ov.is_empty() ||
                         m_height_ov.width() != sprite_size.width() ||
                         m_height_ov.height() != sprite_size.height();

  if (needs_height_ov)
  {
    // Cleared first, so a stroke landing while we calculate is not lost
    heightmap_overlay_changed = false;

    QImage heightOverlay = get_heightmap_overlay();
    CImg<float> heightOv = QImage2CImg(heightOverlay);
    if (!heightOv.is_empty())
    {
      heightOv = heightOv.mul(heightOv.get_channel(3) / 255.0);
      m_height_ov = calculate_normal(heightOv.channel(0), 5000, 0);
    }
  }

  if (m_height_ov.is_empty())
  {
    normal_mutex.unlock();
    return;
  }

  if (update_tileable)
  {
    set_current_heightmap(0);
    calculate_heightmap();
    calculate_distance();
    calculate_specular();
  }

  if (update_tileable)
  {
    update_tileable = false;
    distance_requested = true;
  }

  if (updateEnhance)
  {
    //for (int i = 0; i < rlist.count(); i++)
    {
      m_emboss_normal = calculate_normal(m_gray * 10.0, normal_depth, normal_blur_radius);
    }
  }

  if (updateDistance)
  {
    new_distance = modify_distance();
  }

  if (updateBump)
  {
    //for (int i = 0; i < rlist.count(); i++)
    {
      m_distance_normal = calculate_normal(new_distance, normal_bisel_depth * normal_bisel_distance, normal_bisel_blur_radius);
    }
  }


  if (m_normal.width() == 0 || m_normal.height() == 0)
  {
    m_normal = m_emboss_normal;
  }

  foreach (QRect rect, rlist)
  {
    int xmin = 0, xmax = texture.width() - 1;
    int ymin = 0, ymax = texture.height() - 1;

    if (rect != QRect(0, 0, 0, 0))
    {
      rect.getCoords(&xmin, &ymin, &xmax, &ymax);
    }


    const uchar *base = normalOverlay.constBits();
    const qsizetype stride = normalOverlay.bytesPerLine();
#pragma omp parallel for

    for (int y = ymin; y <= ymax; ++y)
    {
      const uchar *line = base + y * stride;
      for (int x = xmin; x <= xmax; ++x)
      {
        float nr, ng, nb, norm, r, g, b, a;
        const uchar A = line[4 * x + 3];
        const float inv = A ? 1.0f / A : 0.0f;
        r = line[4 * x + 0] * inv * 2 - 1;
        g = line[4 * x + 1] * inv * 2 - 1;
        b = line[4 * x + 2] * inv * 2 - 1;
        a = A / 255.0f;
        nr = m_emboss_normal(x, y, 0, 0) * 3 / 2.0 + m_distance_normal(x, y, 0, 0) * 3 / 2.0 + m_height_ov(x, y, 0, 0);
        ng = m_emboss_normal(x, y, 0, 1) * 3 / 2.0 + m_distance_normal(x, y, 0, 1) * 3 / 2.0 + m_height_ov(x, y, 0, 1);
        nb = m_emboss_normal(x, y, 0, 2) * 3 / 2.0 + m_distance_normal(x, y, 0, 2) * 3 / 2.0 + m_height_ov(x, y, 0, 2);

        nr = nr * (1 - a) + (r)*a;
        ng = ng * (1 - a) + (g)*a;
        nb = nb * (1 - a) + (b)*a;
        norm = sqrtf(nr * nr + ng * ng + nb * nb);

        if (norm > 0.0f)
        {
          m_normal(x, y, 0, 0) = 255.0 * (nr / norm * 0.5 + 0.5);
          m_normal(x, y, 0, 1) = 255.0 * (ng / norm * 0.5 + 0.5);
          m_normal(x, y, 0, 2) = 255.0 * (nb / norm * 0.5 + 0.5);
        }
        else
        {
          m_normal(x, y, 0, 0) = 127.5;
          m_normal(x, y, 0, 1) = 127.5;
          m_normal(x, y, 0, 2) = 255.0;
        }

      }
    }
  }

  normal_ready.lock();
  sprite.set_image(TextureTypes::Normal, CImg2QImage(m_normal));
  normal_ready.unlock();

  processed();
  normal_mutex.unlock();

}

CImg<float> ImageProcessor::calculate_normal(CImg<float> in, int depth, int blur_radius, QRect r)
{
  QSize s = sprite.size();

  CImg<float> img(in);

  if (img.width() == s.width() * 3)
  {
    img.blur(blur_radius / 3.0, true, true);
  }
  else
  {
    //    img.resize(-300,-300,-100,-100,0,2);
    img.blur(blur_radius / 3.0);
    //    img.crop(s.width(),s.height(),2*s.width()-1, 2*s.height()-1);
  }
  int xs, xe, ys, ye;
  if (r == QRect(0, 0, 0, 0))
  {
    xs = 0;
    xe = img.width() - 1;
    ys = 0;
    ye = img.height() - 1;
  }
  else
  {
    xs = r.left();
    xe = r.right();
    ys = r.top();
    ye = r.bottom();
  }

  CImg<float> normals(img.width(), img.height(), 1, 3);

  CImg<float> out(s.width(), s.height(), 1, 3);

  img /= 255.0;

int w = img.width();
int h = img.height();

float dx, dy;
#pragma omp parallel for collapse(2) private(dx, dy)
      for (int x = xs; x <= xe; x++)
      {
        for (int y = ys; y <= ye; y++)
        {

          if (current_heightmap(x, y, 0, 3) == 0.0)
          {
            normals(x, y, 0, 0) = 0;
            normals(x, y, 0, 1) = 0;
            normals(x, y, 0, 2) = 1;
            continue;
          }

          if (x == 0)
          {
            dx = -3 * img(x, y) + 4 * img(x + 1, y) - img(x + 2, y);
          }
          else if (x == w - 1)
          {
            dx = 3 * img(x, y) - 4 * img(x - 1, y) + img(x - 2, y);
          }
          else
          {
            dx = -img(x - 1, y) + img(x + 1, y);
          }

          if (y == 0)
          {
            dy = -3 * img(x, y) + 4 * img(x, y + 1) - img(x, y + 2);
          }
          else if (y == h - 1)
          {
            dy = 3 * img(x, y) - 4 * img(x, y - 1) + img(x, y - 2);
          }
          else
          {
            dy = -img(x, y - 1) + img(x, y + 1);
          }

          normals(x, y, 0, 0) = -dx * (depth / 100.0) * normalInvertX;
          normals(x, y, 0, 1) = dy * (depth / 100.0) * normalInvertY;
          normals(x, y, 0, 2) = 1.0;
        }
      }
  //  normals *= 255.0;
  if (tileable)
  {
    int w = s.width() / h_frames;
    int h = s.height() / v_frames;

    int i, j;
#pragma omp parallel for collapse(2)
    for (i = 0; i < h_frames; i++)
    {
      for (j = 0; j < v_frames; j++)
      {
        int si = i * 3 + 1;
        int sj = j * 3 + 1;
        CImg<float> frame_normal = normals.get_crop(si * w, sj * h, (si + 1) * w - 1, (sj + 1) * h - 1);
        out.draw_image(i * w, j * h, frame_normal);
      }
    }
  }
  else
  {
    out = normals;
  }
  return out;
}

void ImageProcessor::copy_settings(ProcessorSettings s) { settings = s; }

ProcessorSettings ImageProcessor::get_settings() { return settings; }

int ImageProcessor::get_normal_depth() { return normal_depth; }

int ImageProcessor::get_normal_blur_radius() { return normal_blur_radius; }

bool ImageProcessor::get_normal_bisel_soft() { return normal_bisel_soft; }

int ImageProcessor::get_normal_bisel_depth() { return normal_bisel_depth; }

int ImageProcessor::get_normal_bisel_distance()
{
  return normal_bisel_distance;
}

int ImageProcessor::get_normal_bisel_blur_radius()
{
  return normal_bisel_blur_radius;
}

int ImageProcessor::get_normal_invert_x() { return normalInvertX; }

int ImageProcessor::get_normal_invert_y() { return normalInvertY; }

QImage *ImageProcessor::get_texture()
{
  sprite.get_image(TextureTypes::Diffuse, &texture);

  /* Nothing loaded yet, painting on a null image only gives warnings */
  bool ov_changed = texture_revisions[static_cast<int>(TextureTypes::TextureOverlay)] != sprite.get_revision(TextureTypes::TextureOverlay);
  bool dif_changed = texture_revisions[static_cast<int>(TextureTypes::Diffuse)] != sprite.get_revision(TextureTypes::Diffuse);
  if (last_texture.isNull() || !(ov_changed || dif_changed))
    return &last_texture;

  texture_revisions[static_cast<int>(TextureTypes::TextureOverlay)] = sprite.get_revision(TextureTypes::TextureOverlay);
  texture_revisions[static_cast<int>(TextureTypes::Diffuse)] = sprite.get_revision(TextureTypes::Diffuse);

  QImage ov(texture.size(), QImage::Format_RGBA8888_Premultiplied);
  sprite.get_image(TextureTypes::TextureOverlay, &ov);
  last_texture.fill(Qt::transparent);
  QPainter p(&last_texture);
  p.drawImage(last_texture.rect(), texture);
  p.drawImage(last_texture.rect(), ov);
  sprite.set_image(TextureTypes::Color, last_texture);
  return &last_texture;
}

QImage *ImageProcessor::get_normal()
{
  sprite.get_image(TextureTypes::Normal, &last_normal);
  if (useNormalAlpha)
  {
    SetAlphaChannel(texture, last_normal);
  }
  return &last_normal;
}

QImage *ImageProcessor::get_parallax()
{
  sprite.get_image(TextureTypes::Parallax, &last_parallax);
  if (useParallaxAlpha)
  {
    SetAlphaChannel(texture, last_parallax);
  }
  return &last_parallax;
}

QImage *ImageProcessor::get_specular()
{
  sprite.get_image(TextureTypes::Specular, &last_specular);
  if (useSpecularAlpha)
  {
    SetAlphaChannel(texture, last_specular);
  }
  return &last_specular;
}

QImage *ImageProcessor::get_occlusion()
{
  sprite.get_image(TextureTypes::Occlussion, &last_occlussion);
  if (useOcclusionAlpha)
  {
    SetAlphaChannel(texture, last_occlussion);
  }
  return &last_occlussion;
}

QImage ImageProcessor::get_texture_overlay()
{
  sprite.get_image(TextureTypes::TextureOverlay, &textureOverlay);
  return textureOverlay;
}

void ImageProcessor::set_texture_overlay(QImage to)
{
  sprite.set_image(TextureTypes::TextureOverlay, to);
}

void ImageProcessor::get_current_diffuse(QImage *diffuse)
{
  get_current_frame()->get_image(TextureTypes::Diffuse, diffuse);
}

void ImageProcessor::request_rect(QRect r)
{
  rect_requested = rect_requested.united(r);
}

void ImageProcessor::set_normal_counter(int c) { normal_counter = c; }

void ImageProcessor::set_parallax_counter(int c) { parallax_counter = c; }

void ImageProcessor::set_specular_counter(int c) { specular_counter = c; }

void ImageProcessor::set_occlussion_counter(int c) { occlussion_counter = c; }

QImage ImageProcessor::get_normal_overlay()
{
  sprite.get_image(TextureTypes::NormalOverlay, &normalOverlay);
  return normalOverlay;
}

void ImageProcessor::set_normal_overlay(QImage no)
{
  sprite.set_image(TextureTypes::NormalOverlay, no);
  normal_mutex.lock();
  get_normal_overlay();
  normal_mutex.unlock();
}

void ImageProcessor::set_normal_overlay_rect(QImage patch, QRect r)
{
  Q_UNUSED(r);
  set_normal_overlay(patch);
}

QImage ImageProcessor::get_parallax_overlay()
{
  sprite.get_image(TextureTypes::ParallaxOverlay, &parallaxOverlay);
  return parallaxOverlay;
}

void ImageProcessor::set_parallax_overlay(QImage po)
{
  parallax_overlay_used = true;
  sprite.set_image(TextureTypes::ParallaxOverlay, po);
}

QImage ImageProcessor::get_specular_overlay()
{
  sprite.get_image(TextureTypes::SpecularOverlay, &specularOverlay);
  return specularOverlay;
}

void ImageProcessor::set_specular_overlay(QImage so)
{
  specular_overlay_used = true;
  sprite.set_image(TextureTypes::SpecularOverlay, so);
}

QImage ImageProcessor::get_heightmap_overlay()
{
  sprite.get_image(TextureTypes::HeightmapOverlay, &heightOverlay);
  return heightOverlay;
}

void ImageProcessor::set_heightmap_overlay(QImage ho)
{
  heightmap_overlay_changed = true;
  sprite.set_image(TextureTypes::HeightmapOverlay, ho);
}

QImage ImageProcessor::get_occlusion_overlay()
{
  sprite.get_image(TextureTypes::OcclussionOverlay,
                   &occlussionOverlay);
  return occlussionOverlay;
}

void ImageProcessor::set_occlussion_overlay(QImage oo)
{
  occlussion_overlay_used = true;
  sprite.set_image(TextureTypes::OcclussionOverlay, oo);
}

bool ImageProcessor::get_parallax_invert() { return parallax_invert; }

void ImageProcessor::set_parallax_invert(bool invert)
{
  parallax_invert = invert;
  parallax_counter = 1;
}

void ImageProcessor::set_parallax_focus(int focus)
{
  parallax_focus = focus;
  parallax_counter = 1;
}

int ImageProcessor::get_parallax_focus() { return parallax_focus; }

void ImageProcessor::set_parallax_soft(int soft)
{
  parallax_soft = soft;
  parallax_counter = 1;
}

int ImageProcessor::get_parallax_soft() { return parallax_soft; }

int ImageProcessor::get_parallax_thresh() { return parallax_max; }

void ImageProcessor::set_parallax_thresh(int thresh)
{
  parallax_max = thresh;
  parallax_counter = 1;
}

int ImageProcessor::get_parallax_min() { return parallax_min; }

void ImageProcessor::set_parallax_min(int min)
{
  parallax_min = min;

  parallax_counter = 1;
}

ParallaxType ImageProcessor::get_parallax_type() { return parallax_type; }

void ImageProcessor::set_parallax_type(ParallaxType ptype)
{
  parallax_type = ptype;

  parallax_counter = 1;
}

int ImageProcessor::get_parallax_quantization()
{
  return parallax_quantization;
}

void ImageProcessor::set_parallax_quantization(int q)
{
  parallax_quantization = q;

  parallax_counter = 1;
}

void ImageProcessor::set_parallax_erode_dilate(int value)
{
  parallax_erode_dilate = value;

  parallax_counter = 1;
}

int ImageProcessor::get_parallax_erode_dilate()
{
  return parallax_erode_dilate;
}

void ImageProcessor::set_parallax_contrast(int contrast)
{
  parallax_contrast = contrast / 1000.0;

  parallax_counter = 1;
}

double ImageProcessor::get_parallax_contrast() { return parallax_contrast; }

void ImageProcessor::set_parallax_brightness(int brightness)
{
  parallax_brightness = brightness;

  parallax_counter = 1;
}

int ImageProcessor::get_parallax_brightness() { return parallax_brightness; }

void ImageProcessor::set_specular_blur(int blur)
{
  specular_blur = blur;
  specular_counter = 1;
}

int ImageProcessor::get_specular_blur() { return specular_blur; }

void ImageProcessor::set_specular_bright(int bright)
{
  specular_bright = bright;
  specular_counter = 1;
}

int ImageProcessor::get_specular_bright() { return specular_bright; }

void ImageProcessor::set_specular_invert(bool invert)
{
  specular_invert = invert;
  specular_counter = 1;
}

bool ImageProcessor::get_specular_invert() { return specular_invert; }

void ImageProcessor::set_specular_thresh(int thresh)
{
  specular_thresh = thresh;
  specular_counter = 1;
}

int ImageProcessor::get_specular_trhesh() { return specular_thresh; }

void ImageProcessor::set_specular_contrast(int contrast)
{
  specular_contrast = contrast / 1000.0;
  specular_counter = 1;
}

double ImageProcessor::get_specular_contrast() { return specular_contrast; }

void ImageProcessor::set_occlusion_blur(int blur)
{
  occlusion_blur = blur;
  occlussion_counter = 1;
}

int ImageProcessor::get_occlusion_blur() { return occlusion_blur; }

void ImageProcessor::set_occlusion_bright(int bright)
{
  occlusion_bright = bright;
  occlussion_counter = 1;
}

int ImageProcessor::get_occlusion_bright() { return occlusion_bright; }

void ImageProcessor::set_occlusion_invert(bool invert)
{
  occlusion_invert = invert;
  occlussion_counter = 1;
}

bool ImageProcessor::get_occlusion_invert() { return occlusion_invert; }

void ImageProcessor::set_occlusion_thresh(int thresh)
{
  occlusion_thresh = thresh;
  occlussion_counter = 1;
}

int ImageProcessor::get_occlusion_trhesh() { return occlusion_thresh; }

void ImageProcessor::set_occlusion_contrast(int contrast)
{
  occlusion_contrast = contrast / 1000.0;
  occlussion_counter = 1;
}

double ImageProcessor::get_occlusion_contrast() { return occlusion_contrast; }

void ImageProcessor::set_occlusion_distance_mode(bool distance_mode)
{
  occlusion_distance_mode = distance_mode;
  occlussion_counter = 1;
}

bool ImageProcessor::get_occlusion_distance_mode()
{
  return occlusion_distance_mode;
}

void ImageProcessor::set_occlusion_distance(int distance)
{
  occlusion_distance = distance;
  occlussion_counter = 1;
}

int ImageProcessor::get_occlusion_distance() { return occlusion_distance; }

ProcessorSettings &ProcessorSettings::operator=(ProcessorSettings other)
{
  *tileable = *(other.tileable);
  *gradient_end = *(other.gradient_end);
  *parallax_max = *(other.parallax_max);
  *parallax_min = *(other.parallax_min);
  *parallax_soft = *(other.parallax_soft);
  *parallax_type = *(other.parallax_type);
  *parallax_focus = *(other.parallax_focus);
  *parallax_invert = *(other.parallax_invert);
  *parallax_contrast = *(other.parallax_contrast);
  *parallax_brightness = *(other.parallax_brightness);
  *parallax_erode_dilate = *(other.parallax_erode_dilate);
  *parallax_quantization = *(other.parallax_quantization);
  *normal_depth = *(other.normal_depth);
  *normalInvertX = *(other.normalInvertX);
  *normalInvertY = *(other.normalInvertY);
  *normalInvertZ = *(other.normalInvertZ);
  *normal_bisel_soft = *(other.normal_bisel_soft);
  *normal_bisel_depth = *(other.normal_bisel_depth);
  *normal_blur_radius = *(other.normal_blur_radius);
  *normal_bisel_distance = *(other.normal_bisel_distance);
  *normal_bisel_blur_radius = *(other.normal_bisel_blur_radius);
  *specular_blur = *(other.specular_blur);
  *specular_bright = *(other.specular_bright);
  *specular_invert = *(other.specular_invert);
  *specular_thresh = *(other.specular_thresh);
  *specular_contrast = *(other.specular_contrast);
  *occlusion_blur = *(other.occlusion_blur);
  *occlusion_bright = *(other.occlusion_bright);
  *occlusion_invert = *(other.occlusion_invert);
  *occlusion_thresh = *(other.occlusion_thresh);
  *occlusion_contrast = *(other.occlusion_contrast);
  *occlusion_distance = *(other.occlusion_distance);
  *occlusion_distance_mode = *(other.occlusion_distance_mode);

  lightList->clear();
  foreach (LightSource *light, *(other.lightList))
  {
    LightSource *l = new LightSource();
    l->copy_settings(light);
    lightList->append(l);
  }

  return *this;
}

QImage ImageProcessor::get_heightmap()
{
  QImage heightmap;
  sprite.get_image(TextureTypes::Heightmap, &heightmap);
  return heightmap.copy();
}

void ImageProcessor::set_light_list(QList<LightSource *> &list)
{
  lightList.clear();
  foreach (LightSource *light, list)
  {
    LightSource *l = new LightSource();
    l->copy_settings(light);
    lightList.append(l);
  }
}

QList<LightSource *> *ImageProcessor::get_light_list_ptr()
{
  return &lightList;
}

void ImageProcessor::set_position(QVector3D new_pos)
{
  position = new_pos;
  positionChanged();
}

QVector3D *ImageProcessor::get_position() { return &position; }

void ImageProcessor::set_offset(QVector3D new_off) { offset = new_off; }

QVector3D *ImageProcessor::get_offset() { return &offset; }

void ImageProcessor::set_selected(bool s) { selected = s; }

bool ImageProcessor::get_selected() { return selected; }

void ImageProcessor::set_zoom(float new_zoom)
{
  zoom = new_zoom;
  processed();
}

float ImageProcessor::get_zoom() { return zoom; }

void ImageProcessor::set_sx(float new_sx) { sx = new_sx; }

float ImageProcessor::get_sx() { return sx; }

void ImageProcessor::set_sy(float new_sy) { sy = new_sy; }

float ImageProcessor::get_sy() { return sy; }

void ImageProcessor::set_tile_x(bool tx)
{
  tileX = tx;
  /* TODO remove this when properly handling tile feature */
  set_rotation(0);
  processed();
}

bool ImageProcessor::get_tile_x() { return tileX; }

void ImageProcessor::set_tile_y(bool ty)
{
  tileY = ty;
  /* TODO remove this when properly handling tile feature */
  set_rotation(0);
  processed();
}

bool ImageProcessor::get_tile_y() { return tileY; }

void ImageProcessor::set_is_parallax(bool p)
{
  is_parallax = p;
  processed();
}

bool ImageProcessor::get_is_parallax() { return is_parallax; }

void ImageProcessor::set_connected(bool c) { connected = c; }

bool ImageProcessor::get_connected() { return connected; }

void ImageProcessor::set_rotation(float r)
{
  rotation = r;
  processed();
}

float ImageProcessor::get_rotation()
{
  return rotation;
}

int ImageProcessor::get_current_frame_id()
{
  return current_frame_id;
}

void ImageProcessor::set_current_frame_id(int id)
{

  if (id >= get_frame_count())
    id = get_frame_count() - 1;
  else if (id < 0)
    id = 0;

  current_frame_id = id;

  frameChanged(id);
  processed();
}

Sprite *ImageProcessor::get_current_frame()
{
  return &sprite;
}

int ImageProcessor::get_frame_count()
{
  return vertices.count();
}

void ImageProcessor::next_frame()
{
  if (!current_animation)
  {
    return;
  }
  if (current_animation->frames_id.size() <= 0)
    return;

  int idx = (current_animation->idx + 1) % current_animation->frames_id.size();
  current_frame_id = current_animation->getFrame(idx);

  frameChanged(current_frame_id);
  processed();
}

void ImageProcessor::remove_frame(int id)
{

  current_animation->frames_id.remove(id);
}

void ImageProcessor::playAnimation(bool play)
{
  play ? animation.start() : animation.stop();
}

void ImageProcessor::setAnimationRate(int fps)
{
  animation.setInterval(1000.0 / fps);
}

void ImageProcessor::remove_current_frame() {}

int ImageProcessor::WrapCoordinate(int coord, int interval)
{
  coord %= interval;
  if (coord < 0)
  {
    coord += interval;
  }
  return coord;
}

bool ImageProcessor::overlay_channels(const QImage &in, CImg<float> *value, CImg<float> *alpha)
{
  QImage src = in;
  if (src.format() != QImage::Format_RGBA8888 &&
      src.format() != QImage::Format_RGBA8888_Premultiplied)
    src.convertTo(QImage::Format_RGBA8888_Premultiplied);

  const int w = src.width(), h = src.height();
  *value = CImg<float>(w, h, 1, 1);
  *alpha = CImg<float>(w, h, 1, 1);

  const uchar *base = src.constBits();
  const qsizetype stride = src.bytesPerLine();
  float *value_data = value->data(), *alpha_data = alpha->data();

  // Free while we are reading the bytes anyway, and an all zero overlay
  // leaves the map untouched
  int used = 0;

#pragma omp parallel for reduction(| : used)
  for (int y = 0; y < h; y++)
  {
    const uchar *line = base + y * stride;
    float *v = value_data + (size_t)y * w;
    float *a = alpha_data + (size_t)y * w;
    for (int x = 0; x < w; x++)
    {
      v[x] = (float)line[4 * x];
      a[x] = (float)(line[4 * x + 3] / 255.0);
      used |= line[4 * x] | line[4 * x + 3];
    }
  }

  return used != 0;
}

QImage ImageProcessor::CImg2QImage(const CImg<uchar> &in)
{
  int w = in.width(), h = in.height(), channels = in.spectrum();

  QImage::Format format;

  switch (channels)
  {
    case 1:
      format = QImage::Format_Grayscale8;
      break;
    case 3:
      format = QImage::Format_RGB888;
      break;
    case 4:
      format = QImage::Format_RGBA8888;
      break;
    default:
      /* Two channels or anything else has no format here, and building a
       * QImage with an uninitialized one is undefined */
      return QImage();
  }

  QImage out(w, h, format);

  // Taken before the loop, scanLine detaches and that is not thread safe
  unsigned char *base = out.bits();
  const qsizetype stride = out.bytesPerLine();

#pragma omp parallel for
  for (int y = 0; y < h; y++)
  {
    unsigned char *dst = base + y * stride;
    for (int x = 0; x < w; x++)
    {
      for (int c = 0; c < channels; c++)
      {
        *dst = in(x, y, 0, c);
        dst++;
      }
    }
  }

  return out;
}

CImg<uchar> ImageProcessor::QImage2CImg(QImage in)
{
  int channels;
  switch (in.format())
  {
    case QImage::Format_RGBA8888:
    case QImage::Format_RGBA8888_Premultiplied:
      channels = 4;
      break;
    case QImage::Format_RGB888:
      channels = 3;
      break;
    case QImage::Format_Grayscale8:
      channels = 1;
      break;
    case QImage::Format_RGB32:
      channels = 3;
      in = in.convertToFormat(QImage::Format_RGB888);
      break;
    case QImage::Format_ARGB32:
      channels = 4;
      in.convertTo(QImage::Format_RGBA8888);
      break;
    case QImage::Format_ARGB32_Premultiplied:
      channels = 4;
      in.convertTo(QImage::Format_RGBA8888_Premultiplied);
      break;
    default:
      channels = 0;
  }

  int w = in.width(), h = in.height();

  //  CImg<uchar> srt(in.bits(), channels, w, h, 1);
  //  srt.permute_axes("yzcx");

  CImg<uchar> srt(w, h, 1, channels);

#pragma omp parallel for
  cimg_forY(srt, y)
  {
    // const, so no detach and no copy, and safe to read from threads
    const unsigned char *src = in.constScanLine(y);
    cimg_forX(srt, x)
    {
      for (int c = 0; c < channels; c++)
      {
        srt(x, y, 0, c) = *src;
        src++;
      }
    }
  }
  return srt;
}

bool ImageProcessor::get_use_normal_alpha()
{
  return useNormalAlpha;
}

void ImageProcessor::set_use_normal_alpha(bool a)
{
  useNormalAlpha = a;
  processed();
}

bool ImageProcessor::get_use_parallax_alpha()
{
  return useParallaxAlpha;
}

void ImageProcessor::set_use_parallax_alpha(bool a)
{
  useParallaxAlpha = a;
  processed();
}

bool ImageProcessor::get_use_specular_alpha()
{
  return useSpecularAlpha;
}

void ImageProcessor::set_use_specular_alpha(bool a)
{
  useSpecularAlpha = a;
  processed();
}

bool ImageProcessor::get_use_occlusion_alpha()
{
  return useOcclusionAlpha;
}

void ImageProcessor::set_use_occlusion_alpha(bool a)
{
  useOcclusionAlpha = a;
  processed();
}

int ImageProcessor::get_frame_at_point(QPoint point)
{
  float w = texture.width() / h_frames;
  float h = texture.height() / v_frames;
  for (int i = 0; i < get_frame_count(); i++)
  {
    QRect rect(texture.width() * vertices[i][3], texture.height() * vertices[i][14], w, h);
    if (rect.contains(point))
    {
      return i;
    }
  }
  return 0;
}

Animation *ImageProcessor::getAnimation(QString name)
{
  for (int i = 0; i < animation_list.size(); i++)
  {
    if (animation_list.at(i).name == name)
    {
      return &animation_list[i];
    }
  }
  return nullptr;
}

QStringList ImageProcessor::getAnimationNames()
{
  QStringList list;
  foreach (Animation animation, animation_list)
  {
    list.append(animation.name);
  }
  return list;
}

void ImageProcessor::setCurrentAnimation(QString name)
{
  current_animation = getAnimation(name);
  if (current_animation)
    current_animation_name = name;
}

QString ImageProcessor::getCurrentAnimationName()
{
  return current_animation_name;
}

Animation *ImageProcessor::getCurrentAnimation()
{

  return current_animation;
}

void ImageProcessor::setFrameMode(QString mode)
{
  frame_mode = mode;
  processed();
}

QImage ImageProcessor::getFrameImage(int frame)
{
  if (frame >= 0)
  {
    QRect rect = getFrameRect(frame);
    return texture.copy(rect);
  }
  else
  {
    QSize s(texture.width() / h_frames, texture.height() / v_frames);
    QImage image(s, texture.format());
    image.fill(Qt::transparent);
    return image.copy();
  }
}

QImage ImageProcessor::getFrameImage(int x, int y)
{
  if ((x < 0) || (y < 0) || (x >= h_frames) || (y >= v_frames))
  {
    QImage empty(texture.size(), QImage::Format_RGBA8888_Premultiplied);
    empty.fill(Qt::transparent);
    return empty;
  }

  int frame = h_frames * y + x;
  return getFrameImage(frame);
}

QRect ImageProcessor::getFrameRect(int frame)
{
  float h = texture.height() / v_frames;
  float w = texture.width() / h_frames;
  return QRect(texture.width() * vertices[frame][3], texture.height() * vertices[frame][14], w, h);
}

QRect ImageProcessor::getFrameRect(int x, int y)
{
  int frame = h_frames * y + x;
  return getFrameRect(frame);
}

void ImageProcessor::setHFrames(int h)
{
  h_frames = h;
}

void ImageProcessor::setVFrames(int v)
{
  v_frames = v;
}

int ImageProcessor::getHFrames()
{
  return h_frames;
}

int ImageProcessor::getVFrames()
{
  return v_frames;
}

void ImageProcessor::getFramePosition(int frame, int &x, int &y)
{
  x = frame % h_frames;
  y = frame / h_frames;
}

void ImageProcessor::set_tile_neighbour_id(int frame, int x, int y,
                                           int neighbour_frame)
{
  if (!tile_neighbours.contains(frame))
    tile_neighbours[frame] = QVector<int>(9, NeighbourUnset);

  tile_neighbours[frame][y * 3 + x] = neighbour_frame;
}

QHash<int, QVector<int>> ImageProcessor::get_tile_neighbours()
{
  return tile_neighbours;
}

void ImageProcessor::clear_tile_neighbours() { tile_neighbours.clear(); }

void ImageProcessor::removeAnimation(QString name)
{
  for (int i = 0; i < animation_list.size(); i++)
  {
    if (animation_list[i].name == name)
    {
      animation_list.removeAt(i);
      break;
    }
  }
  current_animation = getAnimation("Default");
}

void ImageProcessor::splitInFrames(int h_frames, int v_frames)
{
  QImage original;
  get_current_frame()->get_image(TextureTypes::Diffuse, &original);

  vertices.clear();
  animation_list.clear();
  animation_list.append(Animation("Default"));
  Animation *animation = getAnimation("Default");

  setCurrentAnimation("Default");
  animation->frames_id.clear();
  float w = 1.0 / h_frames;
  float h = 1.0 / v_frames;
  int k = 0;
  for (int i = 0; i < v_frames; i++)
  {
    for (int j = 0; j < h_frames; j++)
    {
      animation->frames_id.append(k);
      k++;

      QVector<float> vertices;
      float py = h * i;
      float px = w * j;
      float current_vertices[20] = {
          -w, -h, 0.0f, px, py + h,     // bot left
          +w, -h, 0.0f, px + w, py + h, // bot right
          -w, +h, 0.0f, px, py,         // top left
          +w, +h, 0.0f, px + w, py,     // top right

      };

      for (int i = 0; i < 20; i++)
      {
        vertices.append(current_vertices[i]);
      }

      this->vertices.append(vertices);
    }
  }

  setHFrames(h_frames);
  setVFrames(v_frames);
  reset_neighbours();
}

QString ImageProcessor::getFrameMode()
{
  return frame_mode;
}
