# Earthscape imagery

Contains modified EUMETSAT data.

The bundled day and night maps use NASA imagery distributed by [Matt Eason’s Live Cloud Maps](https://github.com/matteason/live-cloud-maps/tree/530c011db936adc166e89605e1de2a208fe9752c/static_images/monthly). Source imagery retains its original terms.

- [July daylight](https://raw.githubusercontent.com/matteason/live-cloud-maps/530c011db936adc166e89605e1de2a208fe9752c/static_images/monthly/earth/7.jpg) uses NASA Blue Marble imagery. The runtime JPEG retains the original 8192 × 4096 dimensions.
- [July night](https://raw.githubusercontent.com/matteason/live-cloud-maps/530c011db936adc166e89605e1de2a208fe9752c/static_images/monthly/earth-night/7.jpg) uses NASA Earth at Night imagery. The shader colours the extracted light intensity.
- [Cloud cover](https://clouds.matteason.co.uk/images/4096x2048/clouds.jpg) uses Matt Eason’s processing of EUMETSAT satellite imagery. The bundled JPEG is a static snapshot. Live mode requests the same URL. See the [provider’s attribution and update notes](https://github.com/matteason/live-cloud-maps#licence--attribution).

To rebuild the surface maps with ImageMagick, save the linked July files as earth.jpg and earth-night.jpg in a working directory and run

```sh
magick earth.jpg -strip -quality 92 day.jpg
magick earth-night.jpg -channel R -separate +channel -level 4%,92% -strip -quality 93 lights.jpg
```
