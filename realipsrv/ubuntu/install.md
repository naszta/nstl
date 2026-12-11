# Ubuntu/Debian service install

- Create non login user:

```sh
sudo useradd --system --no-create-home --shell /usr/sbin/nologin netonly
sudo mkdir -p /var/log/realipsrv
sudo chown root:netonly /var/log/realipsrv
sudo chmod 775 /var/log/realipsrv
```

- Installing the current module:

```sh
sudo install -m 644 realipsrv/ubuntu/realip-udp.service /etc/systemd/system/realip-udp.service
sudo systemctl daemon-reload
sudo systemctl enable --now realip-udp.service
systemctl status realip-udp.service
sudo tail -f /var/log/realipsrv/realipsrv.log
```
