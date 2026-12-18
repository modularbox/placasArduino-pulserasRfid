<?php
/**
 * Mapa (Google Maps embed) de cada nodo/ubicación física, para el popup
 * que se abre al hacer clic en el nombre de un nodo en cualquier tabla
 * o en la comparativa. SÍ es parte del entregable real (no es cosa de
 * preview local).
 *
 * La clave se compara contra el valor real de `placa` (columna de
 * rfid_pulseras_lecturas, lo manda el firmware) de forma flexible
 * (sin distinguir mayúsculas/acentos, ver normalizarNombreNodo() en
 * nodo_helpers.php) - así que no hace falta que el nombre del firmware
 * coincida carácter a carácter con estas claves.
 *
 * Para añadir/cambiar una ubicación: solo hay que tocar este array, no
 * hace falta tocar ninguna otra parte del código.
 */
return [
  'Ayuntamiento' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.0599637583364!2d-6.648917187729847!3d39.91767427140543!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19eeb12e711%3A0x75bf748ef7024291!2sC.%20Pl.%20Baja%2C%201%2C%2010882%20Pescueza%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788336929252!5m2!1ses!2ses',
  'Consultorio médico' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.027536246046!2d-6.649130287729831!3d39.918399971405286!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19eb844b8e3%3A0x622fdd056e644fba!2sC.%20Postigo%2C%2021%2C%2010882%20Pescueza%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788336969249!5m2!1ses!2ses',
  'Casa de la Cultura' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.026830226129!2d-6.6488989877297895!3d39.91841577140519!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19ec6cfc131%3A0xd1200c66edbfe10e!2sPl.%20Postigo%2C%206%2C%2010882%20Pescueza%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788337010328!5m2!1ses!2ses',
  'Iglesia' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.06591567503!2d-6.648548287729896!3d39.91754107140537!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19ee8d4e069%3A0xabfe9fb99f35c09!2sCalle%20Iglesia%2C%209%2C%2010882%20Pescueza%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788337040382!5m2!1ses!2ses',
  'Albergue' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.0977795963868!2d-6.645981387729882!3d39.91682797140566!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19f7613c6d7%3A0x35b67cc50fa6e936!2sAlbergue%20La%20Alegr%C3%ADa!5e0!3m2!1ses!2ses!4v1788337072327!5m2!1ses!2ses',
  'Sala Velatorio' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.0652677569688!2d-6.646536187729868!3d39.917555571405465!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df117b341ff7d%3A0x22893098301f562d!2sVelatorio%20Municipal%20de%20Pescueza!5e0!3m2!1ses!2ses!4v1788337103704!5m2!1ses!2ses',
  'Cementerio' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.0672740681034!2d-6.644671887729846!3d39.91751067140557!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df1abc71e4de7%3A0xf3a53973fe7ab559!2sCementerio%20de%20Pescueza!5e0!3m2!1ses!2ses!4v1788337133511!5m2!1ses!2ses',
  'Parque de la Laguna' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.1960449268745!2d-6.643081787729963!3d39.91462877140585!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df1a07741cd79%3A0xd628f790b3e0f5c0!2sLugar%20Arenal%20Pando%2C%202%2C%2010882%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788336824284!5m2!1ses!2ses',
  'Parque del Puente' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.067698565766!2d-6.649623787729862!3d39.917501171405554!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df19e9a05a73f%3A0x20ed82627e4907b1!2sC.%20Pl.%20Baja%2C%2025%2C%2010882%20Pescueza%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788336861555!5m2!1ses!2ses',
  'Pistas Deportivas' => 'https://www.google.com/maps/embed?pb=!1m18!1m12!1m3!1d3060.2067326629403!2d-6.640205787730013!3d39.91438957140622!2m3!1f0!2f0!3f0!3m2!1i1024!2i768!4f13.1!3m3!1m2!1s0xd3df10a0652cecb%3A0xc0811e5f5c1a671e!2sLugar%20Arenal%20Pando%2C%203%2C%2010882%2C%20C%C3%A1ceres!5e0!3m2!1ses!2ses!4v1788336903732!5m2!1ses!2ses',
];
