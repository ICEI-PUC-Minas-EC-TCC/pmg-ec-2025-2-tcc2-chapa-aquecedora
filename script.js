$(document).ready(function () {
    const segmentMap = {
        0: "abcdef",
        1: "bc",
        2: "abdeg",
        3: "abcdg",
        4: "bcfg",
        5: "acdfg",
        6: "acdefg",
        7: "abc",
        8: "abcdefg",
        9: "abcdfg"
    };

    var tempAtual = 0;
    var seconds = 0;

    function updateDigit(digitId, number) {
        const segments = segmentMap[number];
        if (typeof segments === 'string') {
            $(`#${digitId} .segment`).removeClass("on");
            for (let segment of segments) {
                $(`#${digitId} .segment.${segment}`).addClass("on");
            }
        }
    }

    function displayTemperature(temp) {
        const tempParts = temp.toFixed(2).split('.');
        const integerPart = tempParts[0].padStart(3, '0');

        updateDigit("digit0", integerPart[0]);
        updateDigit("digit1", integerPart[1]);
        updateDigit("digit2", integerPart[2]);
        updateDigit("digit3", tempParts[1][0]);
        updateDigit("digit4", tempParts[1][1]);
    }

    $('.btn-save').on('click', function () {
        var valor = $('#temp-desejada').val().toString();
        client.publish('termocentro_target', valor);
    });

    $('.logged').show();

    const ctx = $('#tempChart')[0].getContext('2d');
    const tempData = {
        labels: [],
        datasets: [{
            label: 'Temperatura (°C)',
            borderColor: 'rgba(255, 0, 0, 1)',
            data: [],
            fill: false,
            tension: 0.5
        }]
    };

    const config = {
        type: 'line',
        data: tempData,
        options: {
            scales: {
                x: {
                    type: 'linear',
                    position: 'bottom',
                    title: {
                        display: true,
                        text: 'Tempo (segundos)',
                        color: '#e0e0e0'
                    },
                    ticks: {
                        stepSize: 60,
                        color: '#e0e0e0'
                    },
                    grid: {
                        color: '#333'
                    }
                },
                y: {
                    beginAtZero: false,
                    title: {
                        display: true,
                        text: 'Temperatura (°C)',
                        color: '#e0e0e0'
                    },
                    ticks: {
                        color: '#e0e0e0'
                    },
                    grid: {
                        color: '#333'
                    }
                }
            },
            plugins: {
                legend: {
                    labels: {
                        color: '#e0e0e0'
                    }
                }
            }
        }
    };

    const tempChart = new Chart(ctx, config);

    const client = mqtt.connect('ws://localhost:9001/');

    client.on('connect', function () {
        console.log('Conectado ao broker MQTT');
        client.subscribe('termocentro_leitura');
        client.subscribe('termocentro_target');
        client.subscribe('termocentro_status');   // status ligado/funcionando
        client.subscribe('termocentro_logs');     // mensagens de warning/erro
    });

    client.on('message', function (topic, message) {
        let msg = message.toString();

        if (topic === 'termocentro_leitura') {
            let parsedData = JSON.parse(msg);
            tempAtual = parseFloat(parsedData.temperatura);

            $('#temp-real').text(tempAtual.toFixed(2) + ' ºC');
            tempData.labels.push(seconds);
            tempData.datasets[0].data.push(tempAtual);
            tempChart.update('none');
            seconds++;
        } else if (topic === 'termocentro_status') {
            let status = JSON.parse(msg);

            if (status.ligado) {
                $('#status-ligado').removeClass().addClass('badge bg-success').text('Ligado');
            } else {
                $('#status-ligado').removeClass().addClass('badge bg-danger').text('Desligado');
            }

            if (status.funcionando) {
                $('#status-funcionando').removeClass().addClass('badge bg-success').text('Aquecendo');
            } else {
                $('#status-funcionando').removeClass().addClass('badge bg-warning').text('Parado');
            }
        }

        else if (topic === 'termocentro_logs') {
            let logArea = $('#log-mensagens');
            let timestamp = new Date().toLocaleTimeString();

            // adiciona mensagem no log
            logArea.append(`<p>[${timestamp}] ${msg}</p>`);
            logArea.scrollTop(logArea[0].scrollHeight); // rolar até o fim
        }
    });

    setInterval(() => {
        displayTemperature(tempAtual);
    }, 1000);
});